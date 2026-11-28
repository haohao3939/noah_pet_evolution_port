#include "game/MiniGames.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <SDL_image.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <numeric>

namespace pe {

namespace {

constexpr SDL_Color kListInk{207, 93, 0, 255};
constexpr SDL_Color kBrownInk{110, 1, 1, 255};
constexpr SDL_Color kDarkInk{36, 20, 10, 255};
constexpr SDL_Color kWhiteInk{255, 255, 255, 255};
constexpr SDL_Color kGreenInk{0, 160, 40, 255};
constexpr SDL_Color kRedInk{220, 24, 24, 255};
constexpr SDL_Color kPianoInk{236, 0, 140, 255};

// Exact static resource tables from HornorRoomWnd @ 0065ae54
constexpr uint32_t kCupPixIds[10] = {
    0x11, 0x15, 0x17, 0x19, 0x1B, 0x1D, 0x1F, 0x21, 0x23, 0x13
};
constexpr uint32_t kCupTxtIds[10] = {
    0x12, 0x16, 0x18, 0x1A, 0x1C, 0x1E, 0x20, 0x22, 0x24, 0x14
};
constexpr uint32_t kMedalPixIds[27] = {
    0x42, 0x44, 0x46, 0x66, 0x68, 0x6A, 0x54, 0x56, 0x58,
    0x48, 0x4A, 0x4C, 0x6C, 0x6E, 0x70, 0x5A, 0x5C, 0x5E,
    0x4E, 0x50, 0x52, 0x72, 0x74, 0x76, 0x60, 0x62, 0x64
};
constexpr uint32_t kMedalTxtIds[27] = {
    0x43, 0x45, 0x47, 0x67, 0x69, 0x6B, 0x55, 0x57, 0x59,
    0x49, 0x4B, 0x4D, 0x6D, 0x6F, 0x71, 0x5B, 0x5D, 0x5F,
    0x4F, 0x51, 0x53, 0x73, 0x75, 0x77, 0x61, 0x63, 0x65
};

// Exact QPianoKey::arrPosKey offsets relative to pianokey.png
constexpr int kPianoKeyOffsets[8] = {41, 71, 100, 128, 156, 186, 215, 244};

bool hitRect(int px, int py, int x, int y, int w, int h) {
    return px >= x && py >= y && px < (x + w) && py < (y + h);
}

bool isArenaVenue(VenueKind v) {
    return v == VenueKind::ShotGame || v == VenueKind::SwimGame || v == VenueKind::BalanceGame;
}

bool isSchoolVenue(VenueKind v) {
    return v == VenueKind::MusicGame || v == VenueKind::CultureGame || v == VenueKind::SportsGame;
}

std::string gbkBytesToUtf8(const std::vector<uint8_t>& bytes) {
    if (bytes.empty()) return {};
    size_t len = 0;
    while (len < bytes.size() && bytes[len] != 0) ++len;
    if (len == 0) return {};
#ifdef _WIN32
    int wlen = MultiByteToWideChar(936, 0, reinterpret_cast<const char*>(bytes.data()),
                                   static_cast<int>(len), nullptr, 0);
    if (wlen <= 0) return std::string(reinterpret_cast<const char*>(bytes.data()), len);
    std::wstring wide(static_cast<size_t>(wlen), L'\0');
    MultiByteToWideChar(936, 0, reinterpret_cast<const char*>(bytes.data()),
                        static_cast<int>(len), wide.data(), wlen);
    int ulen = WideCharToMultiByte(CP_UTF8, 0, wide.data(), wlen, nullptr, 0, nullptr, nullptr);
    if (ulen <= 0) return {};
    std::string utf8(static_cast<size_t>(ulen), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), wlen, utf8.data(), ulen, nullptr, nullptr);
    return utf8;
#else
    return std::string(reinterpret_cast<const char*>(bytes.data()), len);
#endif
}

std::string fitTextWidth(TextRenderer* text, const std::string& utf8, int maxPx, int ptSize) {
    if (!text || utf8.empty()) return utf8;
    int w = 0, h = 0;
    text->measureText(utf8, ptSize, false, 0, w, h);
    if (w <= maxPx) return utf8;
    std::string cur = utf8;
    while (!cur.empty()) {
        // Pop one UTF-8 codepoint
        while (!cur.empty() && (static_cast<unsigned char>(cur.back()) & 0xC0) == 0x80) {
            cur.pop_back();
        }
        if (!cur.empty()) cur.pop_back();
        std::string cand = cur + "..";
        text->measureText(cand, ptSize, false, 0, w, h);
        if (w <= maxPx) return cand;
    }
    return utf8;
}

std::string trimAsciiWs(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && static_cast<unsigned char>(s[start]) <= 0x20) ++start;
    size_t end = s.size();
    while (end > start && static_cast<unsigned char>(s[end - 1]) <= 0x20) --end;
    return s.substr(start, end - start);
}

// 1:1 with SwimGameWnd::TrimChinese (SwimGameWnd.c:344-369): keep leading chars with Unicode <= 0x4100
std::string trimChineseUtf8(const std::string& utf8) {
    size_t i = 0;
    while (i < utf8.size()) {
        unsigned char c = static_cast<unsigned char>(utf8[i]);
        uint32_t cp = 0;
        size_t clen = 1;
        if (c < 0x80) {
            cp = c;
            clen = 1;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < utf8.size()) {
            cp = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(utf8[i + 1]) & 0x3Fu);
            clen = 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < utf8.size()) {
            cp = ((c & 0x0Fu) << 12) |
                 ((static_cast<unsigned char>(utf8[i + 1]) & 0x3Fu) << 6) |
                 (static_cast<unsigned char>(utf8[i + 2]) & 0x3Fu);
            clen = 3;
        } else if ((c & 0xF8) == 0xF0 && i + 3 < utf8.size()) {
            cp = ((c & 0x07u) << 18) |
                 ((static_cast<unsigned char>(utf8[i + 1]) & 0x3Fu) << 12) |
                 ((static_cast<unsigned char>(utf8[i + 2]) & 0x3Fu) << 6) |
                 (static_cast<unsigned char>(utf8[i + 3]) & 0x3Fu);
            clen = 4;
        } else {
            break;
        }
        if (cp > 0x4100u) break;
        i += clen;
    }
    return trimAsciiWs(utf8.substr(0, i));
}

size_t findCaseInsensitiveAscii(const std::string& haystack, const std::string& needle) {
    if (needle.empty() || needle.size() > haystack.size()) return std::string::npos;
    for (size_t i = 0; i + needle.size() <= haystack.size(); ++i) {
        bool match = true;
        for (size_t j = 0; j < needle.size(); ++j) {
            unsigned char a = static_cast<unsigned char>(haystack[i + j]);
            unsigned char b = static_cast<unsigned char>(needle[j]);
            if (std::tolower(a) != std::tolower(b)) {
                match = false;
                break;
            }
        }
        if (match) return i;
    }
    return std::string::npos;
}

void drawThickLine(SDL_Renderer* r, int x1, int y1, int x2, int y2, SDL_Color col) {
    SDL_SetRenderDrawColor(r, col.r, col.g, col.b, col.a);
    for (int ox = -2; ox <= 2; ++ox) {
        for (int oy = -2; oy <= 2; ++oy) {
            if (ox * ox + oy * oy <= 4) {
                SDL_RenderDrawLine(r, x1 + ox, y1 + oy, x2 + ox, y2 + oy);
            }
        }
    }
}

std::string lineTileRelPath(char c) {
    if (c >= 'A' && c <= 'Z') {
        return std::string("icons/line/word/big_30/") +
               static_cast<char>(std::tolower(static_cast<unsigned char>(c))) + ".png";
    }
    if (c >= 'a' && c <= 'z') {
        return std::string("icons/line/word/small_30/") + c + ".png";
    }
    if (c == '\'') return "icons/line/word/small_30/_'_.png";
    if (c == '-') return "icons/line/word/small_30/_-_.png";
    if (c == '.') return "icons/line/word/small_30/_._.png";
    return {};
}

std::string eraserTileRelPath(char c) {
    if (c >= 'A' && c <= 'Z') {
        return std::string("icons/eraser/word/big/") +
               static_cast<char>(std::tolower(static_cast<unsigned char>(c))) + ".png";
    }
    if (c >= 'a' && c <= 'z') {
        return std::string("icons/eraser/word/small/") + c + ".png";
    }
    if (c == '\'') return "icons/eraser/word/small/_'_.png";
    if (c == '-') return "icons/eraser/word/small/_-_.png";
    if (c == '.') return "icons/eraser/word/small/_._.png";
    return {};
}

bool isSupportedWordTileChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           c == '\'' || c == '-' || c == '.';
}

// Exact static tables from BaseGameWindow (bin_mips/engspirit)
constexpr int kBaseStayX[10] = {16, 49, 81, 113, 140, 159, 176, 182, 187, 193};
constexpr int kBaseFlightDxLower[10] = {-7, -5, -4, -2, -1, 1, 3, 4, 6, 7};
constexpr int kBaseFlightDxUpper[10] = {-6, -6, -3, -2, 0, 1, 2, 5, 6, 9};

constexpr const char* kBalanceObsPaths[4][2] = {
    {"icons/balance/bomb1.png", "icons/balance/bomb2.png"},
    {"icons/balance/hammer1.png", "icons/balance/hammer2.png"},
    {"icons/balance/stone1.png", "icons/balance/stone2.png"},
    {"icons/balance/wood1.png", "icons/balance/wood2.png"}
};

std::string balanceTileRelPath(char c) {
    if (c >= 'a' && c <= 'z') {
        return std::string("icons/balance/small/") + c + ".png";
    }
    if (c >= 'A' && c <= 'Z') {
        return std::string("icons/balance/big/") + static_cast<char>(std::tolower(static_cast<unsigned char>(c))) + ".png";
    }
    return std::string("icons/balance/small/_") + c + "_.png";
}

bool isAsciiAlphaChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

// 1:1 with ColorChar::TrimChinese (ColorChar.c:27-50): keep leading bytes < 0x80
std::string trimChineseDrumAscii(const std::string& utf8) {
    size_t i = 0;
    while (i < utf8.size() && static_cast<unsigned char>(utf8[i]) < 0x80u) {
        ++i;
    }
    return trimAsciiWs(utf8.substr(0, i));
}

} // namespace

MiniGameManager::~MiniGameManager() {
    destroyWordPicTex();
}

void MiniGameManager::destroyWordPicTex() {
    if (m_wordPicTex) {
        SDL_DestroyTexture(m_wordPicTex);
        m_wordPicTex = nullptr;
    }
    m_wordPicW = 0;
    m_wordPicH = 0;
}

void MiniGameManager::clearCachedTextures() {
    destroyWordPicTex();
}

SDL_Texture* MiniGameManager::nsrTex(uint32_t idx, int* w, int* h) {
    if (!m_host.nsrPack || !m_host.loadMemTex) return nullptr;
    auto bytes = m_host.nsrPack->getEntryBytes(idx);
    if (bytes.empty()) return nullptr;
    return m_host.loadMemTex("nsr:" + std::to_string(idx), bytes, w, h);
}

SDL_Texture* MiniGameManager::fileTex(const std::string& relPath, int* w, int* h) {
    if (!m_host.loadFileTex) return nullptr;
    return m_host.loadFileTex(relPath, w, h);
}

std::string MiniGameManager::nsrTextUtf8(uint32_t idx) const {
    if (!m_host.nsrPack) return {};
    return gbkBytesToUtf8(m_host.nsrPack->getEntryBytes(idx));
}

void MiniGameManager::loadWordPicTex(uint32_t wordId) {
    destroyWordPicTex();
    if (!m_host.dict || !m_host.renderer) return;
    auto bytes = m_host.dict->readWordPicBytes(wordId);
    if (bytes.empty()) return;
    SDL_RWops* rw = SDL_RWFromConstMem(bytes.data(), static_cast<int>(bytes.size()));
    if (!rw) return;
    SDL_Surface* surf = IMG_Load_RW(rw, 1);
    if (!surf) return;
    m_wordPicTex = SDL_CreateTextureFromSurface(m_host.renderer, surf);
    m_wordPicW = surf->w;
    m_wordPicH = surf->h;
    SDL_FreeSurface(surf);
}

void MiniGameManager::rebuildFlatLessons() {
    m_flatLessons.clear();
    if (!m_host.dict || !m_host.dict->isLoaded()) return;
    const auto& grades = m_host.dict->grades();
    for (int gi = 0; gi < static_cast<int>(grades.size()); ++gi) {
        const auto& g = grades[static_cast<size_t>(gi)];
        for (int li = 0; li < static_cast<int>(g.lessons.size()); ++li) {
            const auto& l = g.lessons[static_cast<size_t>(li)];
            FlatLessonEntry e;
            e.gradeIdx = gi;
            e.lessonIdx = li;
            e.labelUtf8 = g.nameUtf8 + " / " + l.nameUtf8;
            e.wordCount = l.wordCount;
            m_flatLessons.push_back(std::move(e));
        }
    }
    if (m_flatIdx < 0 || m_flatIdx >= static_cast<int>(m_flatLessons.size())) m_flatIdx = 0;
    m_flatScroll = std::clamp(m_flatScroll, 0, std::max(0, static_cast<int>(m_flatLessons.size()) - 4));
}

int MiniGameManager::ReviewReportData::stageWordCount(int s) const {
    if (s < 0 || s >= 4) return 0;
    int total = 0;
    for (const auto& entry : stages[static_cast<size_t>(s)]) {
        total += static_cast<int>(entry.dueWordIds.size());
    }
    return total;
}

int MiniGameManager::ReviewReportData::totalCount() const {
    int total = 0;
    for (int s = 0; s < 4; ++s) {
        total += stageWordCount(s);
    }
    return total;
}

bool MiniGameManager::openVenue(int functionId, MiniGameHost host) {
    if (functionId < 3 || functionId > 9) return false;
    m_host = std::move(host);
    m_venue = static_cast<VenueKind>(functionId);
    m_active = true;
    m_rewardGranted = false;
    m_helpPopup.close();
    m_inFeedback = false;
    m_feedbackTimer = 0.0;
    m_inExciseResult = false;
    m_exciseShowCard = false;
    m_reviewMode = false;
    m_pendingReviewWordIds.clear();
    m_editWordSkipped.clear();
    m_skipWords.clear();
    m_reviewPressedStage = -1;
    m_reviewAnimIdx = 0;
    m_reviewAnimAccum = 0.0;
    m_honorPage = 0;
    m_honorDetailIsCup = -1;
    m_scrollDragging = false;
    m_lineDragging = false;

    if (m_venue == VenueKind::HornorRoom) {
        m_stage = MiniGameStage::Playing;
        return true;
    }

    if (!m_host.dict || !m_host.dict->isLoaded()) return false;
    const auto& grades = m_host.dict->grades();
    if (grades.empty()) return false;
    if (m_gradeIdx < 0 || static_cast<size_t>(m_gradeIdx) >= grades.size()) m_gradeIdx = 0;
    const auto& lessons = grades[static_cast<size_t>(m_gradeIdx)].lessons;
    if (m_lessonIdx < 0 || static_cast<size_t>(m_lessonIdx) >= lessons.size()) m_lessonIdx = 0;
    rebuildFlatLessons();

    if (isArenaVenue(m_venue)) {
        m_stage = MiniGameStage::SelectLesson;
    } else {
        pickRandomSchoolSubMode();
        m_reviewReport = buildReviewReport(std::time(nullptr));
        if (m_reviewReport.totalCount() > 0) {
            m_stage = MiniGameStage::ReviewSelectPnum;
        } else {
            m_stage = MiniGameStage::SelectGrade;
        }
    }
    return true;
}

void MiniGameManager::onTextbookChanged() {
    m_gradeIdx = 0;
    m_gradeScroll = 0;
    m_lessonIdx = 0;
    m_lessonScroll = 0;
    m_flatIdx = 0;
    m_flatScroll = 0;
    m_editWordSkipped.clear();
    m_pendingReviewWordIds.clear();
    m_skipWords.clear();
    rebuildFlatLessons();
    if (isSchoolVenue(m_venue)) {
        m_reviewReport = buildReviewReport(std::time(nullptr));
        if (m_stage == MiniGameStage::EditWords || m_stage == MiniGameStage::ReviewSelectLesson) {
            m_stage = MiniGameStage::SelectGrade;
        }
    }
}

void MiniGameManager::pickRandomSchoolSubMode() {
    // 1:1 with WordQueue::getFunc() (WordQueue.c:531-578): random() & 1
    uint32_t flip = static_cast<uint32_t>(m_rng()) & 1u;
    if (m_venue == VenueKind::MusicGame) {
        m_schoolSub = (flip == 0) ? SchoolSubMode::Drum : SchoolSubMode::Piano;
    } else if (m_venue == VenueKind::CultureGame) {
        m_schoolSub = (flip == 0) ? SchoolSubMode::Eraser : SchoolSubMode::Line;
    } else if (m_venue == VenueKind::SportsGame) {
        m_schoolSub = (flip == 0) ? SchoolSubMode::Baseball : SchoolSubMode::Basket;
    }
}

const CwjlLesson* MiniGameManager::currentLesson() const {
    if (!m_host.dict || m_host.dict->grades().empty()) return nullptr;
    const auto& grades = m_host.dict->grades();
    const auto& grade = grades[static_cast<size_t>(std::clamp(m_gradeIdx, 0, static_cast<int>(grades.size()) - 1))];
    if (grade.lessons.empty()) return nullptr;
    return &grade.lessons[static_cast<size_t>(std::clamp(m_lessonIdx, 0, static_cast<int>(grade.lessons.size()) - 1))];
}

LsrWordState MiniGameManager::getWordStateCopy(uint32_t wordId) const {
    if (m_host.lsrWordStates) {
        auto it = m_host.lsrWordStates->find(wordId);
        if (it != m_host.lsrWordStates->end()) {
            return it->second;
        }
    }
    return LsrWordState{};
}

void MiniGameManager::close() {
    if (m_host.onStopWordSound) m_host.onStopWordSound();
    if (m_host.onStopGameSound) m_host.onStopGameSound();
    m_active = false;
    m_helpPopup.close();
    destroyWordPicTex();
}

MiniGameManager::ReviewReportData MiniGameManager::buildReviewReport(std::time_t now) const {
    ReviewReportData report;
    if (!m_host.dict || !m_host.dict->isLoaded() || !m_host.lsrWordStates) return report;

    static constexpr std::time_t kIntervals[4] = {1200, 86400, 604800, 2592000};
    const auto& grades = m_host.dict->grades();
    for (int g = 0; g < static_cast<int>(grades.size()); ++g) {
        const auto& lessons = grades[static_cast<size_t>(g)].lessons;
        for (int l = 0; l < static_cast<int>(lessons.size()); ++l) {
            const auto& lesson = lessons[static_cast<size_t>(l)];
            std::array<std::vector<uint32_t>, 4> buckets;
            for (uint32_t i = 0; i < lesson.wordCount; ++i) {
                uint32_t wid = lesson.firstWordId + i;
                auto it = m_host.lsrWordStates->find(wid);
                if (it == m_host.lsrWordStates->end()) continue;
                const LsrWordState& st = it->second;
                if (st.practiceNum == 0 || st.year < 1970 || st.month < 1 || st.month > 12 ||
                    st.day < 1 || st.day > 31) {
                    continue;
                }
                std::tm tm{};
                tm.tm_year = st.year - 1900;
                tm.tm_mon = st.month - 1;
                tm.tm_mday = st.day;
                tm.tm_isdst = -1;
                std::time_t dayStart = std::mktime(&tm);
                if (dayStart == static_cast<std::time_t>(-1)) continue;
                std::time_t firstStudy = dayStart + static_cast<std::time_t>(st.secOfDay);

                if (st.reviewStage < 1 && now >= firstStudy + kIntervals[0]) {
                    buckets[0].push_back(wid);
                } else if (st.reviewStage < 2 && now >= firstStudy + kIntervals[1]) {
                    buckets[1].push_back(wid);
                } else if (st.reviewStage < 3 && now >= firstStudy + kIntervals[2]) {
                    buckets[2].push_back(wid);
                } else if (st.reviewStage < 4 && now >= firstStudy + kIntervals[3]) {
                    buckets[3].push_back(wid);
                }
            }
            for (int s = 0; s < 4; ++s) {
                if (!buckets[static_cast<size_t>(s)].empty()) {
                    LessonReviewEntry entry;
                    entry.gradeIdx = g;
                    entry.lessonIdx = l;
                    entry.lessonNameUtf8 = lesson.nameUtf8;
                    entry.dueWordIds = std::move(buckets[static_cast<size_t>(s)]);
                    report.stages[static_cast<size_t>(s)].push_back(std::move(entry));
                }
            }
        }
    }
    return report;
}

int MiniGameManager::editSkippedCount() const {
    int cnt = 0;
    for (bool sk : m_editWordSkipped) {
        if (sk) ++cnt;
    }
    return cnt;
}

void MiniGameManager::openEditWordsStage() {
    const CwjlLesson* lesson = currentLesson();
    if (!lesson || lesson->wordCount == 0) return;
    m_editWordSkipped.assign(lesson->wordCount, false);
    m_editWordIdx = 0;
    m_editWordScroll = 0;
    m_stage = MiniGameStage::EditWords;
}

std::string MiniGameManager::normalizeAlphaWord(const std::string& s) const {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        unsigned char uc = static_cast<unsigned char>(c);
        if (std::isalpha(uc)) {
            out.push_back(static_cast<char>(std::tolower(uc)));
        }
    }
    return out;
}

std::vector<std::string> MiniGameManager::wrapUtf8Text(const std::string& s, int maxWidthPx, int fontSize) const {
    std::vector<std::string> lines;
    if (s.empty() || !m_host.text) {
        if (!s.empty()) lines.push_back(s);
        return lines;
    }
    std::string cur;
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        size_t clen = 1;
        if ((c & 0xE0) == 0xC0) clen = 2;
        else if ((c & 0xF0) == 0xE0) clen = 3;
        else if ((c & 0xF8) == 0xF0) clen = 4;
        if (i + clen > s.size()) clen = s.size() - i;
        std::string ch = s.substr(i, clen);
        i += clen;
        if (ch == "\r") continue;
        if (ch == "\n") {
            lines.push_back(cur);
            cur.clear();
            continue;
        }
        std::string test = cur + ch;
        int w = 0, h = 0;
        m_host.text->measureText(test, fontSize, false, 0, w, h);
        if (!cur.empty() && w > maxWidthPx) {
            lines.push_back(cur);
            cur = ch;
        } else {
            cur = std::move(test);
        }
    }
    if (!cur.empty() || lines.empty()) lines.push_back(cur);
    return lines;
}

// 1:1 with ShotGameWnd::generateRandomWord (ShotGameWnd.c:407-420)
std::string MiniGameManager::generateRandomAlphaWord(size_t len) {
    size_t n = std::max<size_t>(1, len);
    std::string out;
    out.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        out.push_back(static_cast<char>('a' + (m_rng() % 26u)));
    }
    return out;
}

// 1:1 with ShotGameWnd::getWordInGroup (ShotGameWnd.c:116-168)
int MiniGameManager::getShotWordInGroup(int exclude1, int exclude2) {
    int n = static_cast<int>(m_roundWords.size());
    if (exclude2 < 0) {
        if (n < 2) return -1;
        int idx = 0;
        do {
            idx = static_cast<int>(m_rng() % static_cast<uint32_t>(n));
        } while (idx == exclude1);
        return idx;
    }
    if (n < 3) return -1;
    int idx = 0;
    do {
        idx = static_cast<int>(m_rng() % static_cast<uint32_t>(n));
    } while (idx == exclude1 || idx == exclude2);
    return idx;
}

// 1:1 with ShotGameWnd::getOptionWord (ShotGameWnd.c:431-599):
// xingJin -> fanYi -> tongYin -> other words in current queue -> same-length random lowercase word
void MiniGameManager::getShotOptionWords(int curIdx, const CwjlWord& cur, std::string& optA, std::string& optB) {
    optA.clear();
    optB.clear();
    std::string target = trimAsciiWs(cur.word);

    auto tryBucket = [&](const std::vector<CwjlRelatedWord>& bucket) -> bool {
        for (const auto& item : bucket) {
            std::string cand = trimAsciiWs(m_host.dict ? m_host.dict->resolveRelatedWord(item) : item.wordUtf8);
            if (cand.empty() || cand == target) continue;
            if (optA.empty()) {
                optA = cand;
            } else if (cand != optA) {
                optB = cand;
                return true;
            }
        }
        return false;
    };

    if (tryBucket(cur.xingJinWords)) return;
    if (tryBucket(cur.fanYiWords)) return;
    if (tryBucket(cur.tongYinWords)) return;

    int g1 = getShotWordInGroup(curIdx);
    if (g1 >= 0) {
        std::string w1 = trimAsciiWs(m_roundWords[static_cast<size_t>(g1)].word);
        if (!w1.empty() && w1 != target && w1 != optA) {
            if (optA.empty()) {
                optA = w1;
            } else if (optB.empty()) {
                optB = w1;
                return;
            }
        }
    }
    int g2 = getShotWordInGroup(curIdx, g1);
    if (g2 >= 0) {
        std::string w2 = trimAsciiWs(m_roundWords[static_cast<size_t>(g2)].word);
        if (!w2.empty() && w2 != target && w2 != optA) {
            if (optA.empty()) {
                optA = w2;
            } else if (optB.empty()) {
                optB = w2;
                return;
            }
        }
    }

    while (optA.empty()) {
        std::string r = generateRandomAlphaWord(target.size());
        if (r != target) optA = std::move(r);
    }
    while (optB.empty()) {
        std::string r = generateRandomAlphaWord(target.size());
        if (r != target && r != optA) optB = std::move(r);
    }
}

// 1:1 with SwimGameWnd::is_char_in_arrary (SwimGameWnd.c:10-30)
bool MiniGameManager::isSwimCharInButtons(char ch) const {
    for (int i = 0; i < m_swimBtnCount; ++i) {
        if (m_swimButtons[static_cast<size_t>(m_swimBtnOffset + i)] == ch) {
            return true;
        }
    }
    return false;
}

// 1:1 with SwimGameWnd::generate_btn_char (SwimGameWnd.c:379-455):
// Only regenerates/shuffles buttons if next needed character is NOT already present
void MiniGameManager::generateSwimButtons() {
    int pos = static_cast<int>(m_typedText.size());
    int len = static_cast<int>(m_swimTargetWord.size());
    if (pos >= len || isSwimCharInButtons(m_swimTargetWord[static_cast<size_t>(pos)])) {
        return;
    }

    m_swimButtons.fill('\0');
    m_swimBtnCount = 0;
    std::array<char, 8> pool{};
    int count = 0;
    for (int i = pos; count < 8 && i < len; ++i) {
        char c = m_swimTargetWord[static_cast<size_t>(i)];
        bool dup = false;
        for (int j = 0; j < count; ++j) {
            if (pool[static_cast<size_t>(j)] == c) {
                dup = true;
                break;
            }
        }
        if (!dup) {
            pool[static_cast<size_t>(count++)] = c;
        }
    }
    for (int i = 0; i < count; ++i) {
        int swapIdx = static_cast<int>(m_rng() % static_cast<uint32_t>(count));
        std::swap(pool[static_cast<size_t>(i)], pool[static_cast<size_t>(swapIdx)]);
    }
    m_swimBtnOffset = (8 - count) / 2;
    m_swimBtnCount = count;
    for (int i = 0; i < count; ++i) {
        m_swimButtons[static_cast<size_t>(m_swimBtnOffset + i)] = pool[static_cast<size_t>(i)];
    }
}

void MiniGameManager::refreshSwimDisplayExample(bool revealAnswer) {
    std::string blanked;
    if (revealAnswer) {
        blanked = m_swimTargetWord;
    } else {
        blanked = m_typedText;
        for (size_t i = m_typedText.size(); i < m_swimTargetWord.size(); ++i) {
            blanked.append("\xE2\x96\xA0"); // U+25A0 solid square matching QChar(0x25a0)
        }
    }
    m_swimDisplayExample = m_swimExamplePrefix + blanked + m_swimExampleSuffix;
}

std::string MiniGameManager::balanceTilePathForTest(char ch) {
    return balanceTileRelPath(ch);
}

void MiniGameManager::getBalanceTileSize(char ch, int& outW, int& outH) {
    outW = 16;
    outH = 22;
    if (fileTex(balanceTileRelPath(ch), &outW, &outH)) {
        outW = std::max(1, outW);
        outH = std::max(1, outH);
    }
}

int MiniGameManager::getBalanceTotalWidth() {
    int total = 0;
    for (char c : m_balanceTiles) {
        int tw = 0, th = 0;
        getBalanceTileSize(c, tw, th);
        total += tw;
    }
    return total;
}

int MiniGameManager::getBalanceTileX(int idx) {
    int x = 0;
    for (int i = 0; i < idx && i < static_cast<int>(m_balanceTiles.size()); ++i) {
        int tw = 0, th = 0;
        getBalanceTileSize(m_balanceTiles[static_cast<size_t>(i)], tw, th);
        x += tw;
    }
    return x + 28;
}

int MiniGameManager::getBalanceTileAt(int lx, int ly) {
    if (m_balanceTiles.empty()) return -1;
    int totalW = getBalanceTotalWidth();
    int w0 = 0, h0 = 0;
    getBalanceTileSize(m_balanceTiles[0], w0, h0);
    if (lx < 28 || ly < 178 || lx > 28 + totalW || ly > 178 + h0) {
        return -1;
    }
    int curX = 28;
    for (int i = 0; i < static_cast<int>(m_balanceTiles.size()); ++i) {
        int tw = 0, th = 0;
        getBalanceTileSize(m_balanceTiles[static_cast<size_t>(i)], tw, th);
        curX += tw;
        if (lx < curX) return i;
    }
    return static_cast<int>(m_balanceTiles.size());
}

void MiniGameManager::checkBalanceWord() {
    bool right = (m_balanceTiles == m_balanceTargetWord);
    m_balanceResult = right ? 1 : 2;
    m_balanceObsVis = right ? 3 : 2;
    finishWordRound(right, false, false);
}

std::vector<MiniGameManager::TimeInfoEntry> MiniGameManager::parseTimeInfoFile(const std::string& relPath) const {
    std::vector<TimeInfoEntry> entries;
    if (!m_host.loadFileBytes) return entries;
    auto bytes = m_host.loadFileBytes(relPath);
    if (bytes.empty()) return entries;

    std::string content(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    size_t pos = 0;
    while (pos < content.size()) {
        size_t eol = content.find('\n', pos);
        if (eol == std::string::npos) eol = content.size();
        std::string line = content.substr(pos, eol - pos);
        pos = eol + 1;
        int hh = 0, mm = 0, ss = 0, ms = 0, val = 0;
        if (std::sscanf(line.c_str(), "%d:%d:%d.%d %d", &hh, &mm, &ss, &ms, &val) == 5) {
            entries.push_back(TimeInfoEntry{hh * 3600000 + mm * 60000 + ss * 1000 + ms, val});
        }
    }
    return entries;
}

void MiniGameManager::buildColorTextChain(std::vector<ColorCharItem>& chain, const std::string& text,
                                          int rectX, int rectY, int rectW, int color) const {
    chain.clear();
    int cx = rectX;
    int cy = rectY;
    for (char c : text) {
        int cw = 10, ch = 16;
        if (m_host.text) {
            m_host.text->measureText(std::string(1, c), 16, true, 0, cw, ch);
            if (cw <= 0) cw = 6;
        }
        ColorCharItem item;
        item.x = cx;
        item.y = cy;
        item.ch = c;
        item.color = color;
        cx += cw;
        if (cx > rectX + rectW) {
            cx = rectX;
            cy += 16;
        }
        chain.push_back(item);
    }
}

void MiniGameManager::appendColorTextChainAt(std::vector<ColorCharItem>& chain, int startX,
                                            int rectX, int rectY, int rectW, const std::string& text, int color) const {
    int cx = startX;
    int cy = rectY;
    for (char c : text) {
        int cw = 10, ch = 16;
        if (m_host.text) {
            m_host.text->measureText(std::string(1, c), 16, true, 0, cw, ch);
            if (cw <= 0) cw = 6;
        }
        ColorCharItem item;
        item.x = cx;
        item.y = cy;
        item.ch = c;
        item.color = color;
        cx += cw;
        if (cx > rectX + rectW) {
            cx = rectX;
            cy += 16;
        }
        chain.push_back(item);
    }
}

void MiniGameManager::recalcMusicColorLayout(std::vector<ColorCharItem>& chain, int, int, int) const {
    for (size_t i = 0; i < chain.size(); ++i) {
        int cw = 10, ch = 16;
        if (m_host.text) {
            m_host.text->measureText(std::string(1, chain[i].ch), 16, true, 0, cw, ch);
            if (cw <= 0) cw = 6;
        }
        int nextMinX = chain[i].x + cw;
        if (i + 1 < chain.size() && chain[i + 1].y == chain[i].y && chain[i + 1].x < nextMinX) {
            chain[i + 1].x = nextMinX;
        }
    }
}

void MiniGameManager::recalcDrumColorLayout(std::vector<ColorCharItem>& chain, int rectX, int rectY, int rectW) const {
    int cx = rectX;
    int cy = rectY;
    for (auto& item : chain) {
        item.x = cx;
        item.y = cy;
        if (item.color == 6) {
            cx += 12;
        } else {
            int cw = 10, ch = 16;
            if (m_host.text) {
                m_host.text->measureText(std::string(1, item.ch), 16, true, 0, cw, ch);
                if (cw <= 0) cw = 6;
            }
            cx += cw;
        }
        if (cx > rectX + rectW) {
            cx = rectX;
            cy += 16;
        }
    }
}

namespace {

int findFirstChainAlphaPos(const std::vector<MiniGameManager::ColorCharItem>& chain) {
    for (int i = 0; i < static_cast<int>(chain.size()); ++i) {
        if (isAsciiAlphaChar(chain[static_cast<size_t>(i)].ch)) return i;
    }
    return -1;
}

int findNextChainAlphaPos(const std::vector<MiniGameManager::ColorCharItem>& chain, int pos) {
    int n = static_cast<int>(chain.size());
    if (n == 0 || pos < 0 || pos >= n) return -1;
    for (int i = pos + 1; i < n; ++i) {
        if (isAsciiAlphaChar(chain[static_cast<size_t>(i)].ch)) return i;
    }
    return -1;
}

int countChainAlphaBefore(const std::vector<MiniGameManager::ColorCharItem>& chain, int pos) {
    int limit = (pos == -1) ? static_cast<int>(chain.size()) : std::min(pos, static_cast<int>(chain.size()));
    int cnt = 0;
    for (int i = 0; i < limit; ++i) {
        if (isAsciiAlphaChar(chain[static_cast<size_t>(i)].ch)) ++cnt;
    }
    return cnt;
}

int countChainAlphaTotal(const std::vector<MiniGameManager::ColorCharItem>& chain) {
    return countChainAlphaBefore(chain, -1);
}

int countChainColor2Alpha(const std::vector<MiniGameManager::ColorCharItem>& chain) {
    int cnt = 0;
    for (const auto& item : chain) {
        if (isAsciiAlphaChar(item.ch) && item.color == 2) ++cnt;
    }
    return cnt;
}

} // namespace

void MiniGameManager::startPianoRound() {
    m_readyStarted = true;
    m_musicCursor = findFirstChainAlphaPos(m_musicUpperChain);
    updatePianoKeysForCursor();
}

void MiniGameManager::updatePianoKeysForCursor() {
    m_musicKeys.fill('\0');
    if (m_musicCursor < 0 || m_musicCursor >= static_cast<int>(m_musicUpperChain.size())) return;
    int charNum = countChainAlphaBefore(m_musicUpperChain, m_musicCursor);
    int targetKey = 0;
    if (!m_musicTimeInfo.empty()) {
        int val = m_musicTimeInfo[static_cast<size_t>(charNum) % m_musicTimeInfo.size()].value;
        targetKey = std::clamp(val - 1, 0, 7);
    }
    char targetCh = m_musicUpperChain[static_cast<size_t>(m_musicCursor)].ch;
    char base = std::islower(static_cast<unsigned char>(targetCh)) ? 'a' : 'A';
    for (int i = 0; i < 8; ++i) {
        char rnd = static_cast<char>(base + ((m_rng() & 0xffu) / 26u));
        if (rnd < base || rnd > base + 25) rnd = static_cast<char>(base + (m_rng() % 26u));
        if (rnd == targetCh) {
            rnd = (rnd == base) ? static_cast<char>(base + 1) : static_cast<char>(rnd - 1);
        }
        m_musicKeys[static_cast<size_t>(i)] = rnd;
    }
    m_musicKeys[static_cast<size_t>(targetKey)] = targetCh;
}

void MiniGameManager::startDrumRound() {
    m_readyStarted = true;
    // DrumMainWnd::RandomRollString + QDrumRoll::SetRollString (DrumMainWnd.c:156-175, QDrumRoll.c:258-344)
    m_drumTrackIdx = static_cast<int>(m_rng() % 5u);
    auto ti = parseTimeInfoFile("icons/Drum/DrumMusic" + std::to_string(m_drumTrackIdx + 1) + ".ti");
    m_drumNotes.clear();
    size_t noteIdx = 0;
    std::vector<size_t> eligibleChainIndices;
    for (size_t ci = 0; ci < m_drumChain.size(); ++ci) {
        char c = m_drumChain[ci].ch;
        if (static_cast<unsigned char>(c) >= 0x80u) break;
        if (isAsciiAlphaChar(c)) {
            if (noteIdx >= ti.size()) break;
            eligibleChainIndices.push_back(ci);
            DrumNote note;
            note.ch = c;
            note.colorIdx = std::clamp(ti[noteIdx].value, 1, 3);
            note.timeMs = ti[noteIdx].timeMs;
            m_drumNotes.push_back(note);
            ++noteIdx;
        }
    }

    // DrumColorTextChain::RandomBlank(4) (DrumColorTextChain.c:252-326) over hittable note slots
    if (!eligibleChainIndices.empty()) {
        int toBlank = std::min<int>(4, static_cast<int>(eligibleChainIndices.size()));
        for (int b = 0; b < toBlank; ++b) {
            for (int tries = 0; tries < 256; ++tries) {
                size_t ci = eligibleChainIndices[m_rng() % eligibleChainIndices.size()];
                if (m_drumChain[ci].color != 6) {
                    m_drumChain[ci].color = 6;
                    break;
                }
            }
        }
    }
    recalcDrumColorLayout(m_drumChain, 48, 124, 250);

    m_drumScrollMs = 0;
    m_drumTickAccum = 0.0;
    m_drumRolling = true;
    m_drumJudge = 0;
    m_drumJudgeTimer = 0.0;
    if (m_host.onPlayGameSound) {
        m_host.onPlayGameSound("icons/Drum/DrumMusic" + std::to_string(m_drumTrackIdx + 1) + ".mp3");
    }
}

bool MiniGameManager::isDrumRollEnd() const {
    if (m_drumNotes.empty()) return true;
    return (m_drumNotes.back().timeMs - m_drumScrollMs) < -669;
}

bool MiniGameManager::isDrumChainFinished() const {
    for (const auto& item : m_drumChain) {
        if (item.color == 6) return false;
    }
    return true;
}

void MiniGameManager::finishDrumPlay() {
    m_drumRolling = false;
    m_drumScrollMs = 0;
    if (m_host.onStopGameSound) m_host.onStopGameSound();
    bool right = true;
    for (const auto& item : m_drumChain) {
        if (item.color == 6 || item.color == 3) {
            right = false;
            break;
        }
    }
    if (m_host.onPlayGameSound) {
        m_host.onPlayGameSound(right ? "icons/sound/小游戏——艺术课胜利音效.mp3"
                                     : "icons/sound/小游戏——艺术课失败音效.mp3");
    }
    finishWordRound(right, false, true);
}

int MiniGameManager::drumBlankCount() const {
    int cnt = 0;
    for (const auto& item : m_drumChain) {
        if (item.color == 6) ++cnt;
    }
    return cnt;
}

void MiniGameManager::forceSchoolSubModeForTest(SchoolSubMode mode) {
    m_schoolSub = mode;
    if (m_stage == MiniGameStage::Playing) {
        setupRound();
    }
}

std::string MiniGameManager::eraserTilePathForTest(char ch) {
    return eraserTileRelPath(ch);
}

int MiniGameManager::basketMoveStopPositionForTest(int moveY) {
    if (moveY > 120 && moveY < 147) return 0;
    if (moveY > 146 && moveY < 175) return 1;
    if (moveY > 174 && moveY < 201) return 2;
    if (moveY > 200 && moveY < 227) return 3;
    return (moveY <= 120) ? 0 : 3;
}

int MiniGameManager::baseAimLaneForTest(int mx, int my) {
    if (my >= 210) return -1;
    int aimX = 158 - ((158 - mx) * 70) / (210 - my);
    if (aimX >= 0 && aimX <= 30) return 0;
    if (aimX >= 31 && aimX <= 62) return 1;
    if (aimX >= 63 && aimX <= 94) return 2;
    if (aimX >= 95 && aimX <= 126) return 3;
    if (aimX >= 127 && aimX <= 159) return 4;
    if (aimX >= 160 && aimX <= 190) return 5;
    if (aimX >= 191 && aimX <= 222) return 6;
    if (aimX >= 223 && aimX <= 254) return 7;
    if (aimX >= 255 && aimX <= 284) return 8;
    if (aimX >= 285 && aimX <= 319) return 9;
    return -1;
}

int MiniGameManager::getLineCellAt(int lx, int ly, int marginPx) const {
    for (int i = 0; i < static_cast<int>(m_lineCells.size()); ++i) {
        const auto& cell = m_lineCells[static_cast<size_t>(i)];
        int mx = std::min(marginPx, cell.w / 3);
        int my = std::min(marginPx, cell.h / 3);
        if (lx >= cell.x + mx && lx < cell.x + cell.w - mx &&
            ly >= cell.y + my && ly < cell.y + cell.h - my) {
            return i;
        }
    }
    return -1;
}

bool MiniGameManager::isLineSnakeValidForTest() const {
    int n = m_lineGridN;
    if (n <= 0 || static_cast<int>(m_lineCells.size()) != n * n || m_lineTargetWord.empty()) return false;
    int len = static_cast<int>(m_lineTargetWord.size());
    std::vector<bool> used(m_lineCells.size(), false);
    std::function<bool(int, int)> dfs = [&](int cellIdx, int pos) -> bool {
        if (m_lineCells[static_cast<size_t>(cellIdx)].ch != m_lineTargetWord[static_cast<size_t>(pos)]) {
            return false;
        }
        if (pos + 1 == len) return true;
        used[static_cast<size_t>(cellIdx)] = true;
        int r = cellIdx / n;
        int c = cellIdx % n;
        static constexpr int dr[4] = {-1, 1, 0, 0};
        static constexpr int dc[4] = {0, 0, -1, 1};
        for (int d = 0; d < 4; ++d) {
            int nr = r + dr[d];
            int nc = c + dc[d];
            if (nr < 0 || nr >= n || nc < 0 || nc >= n) continue;
            int ni = nr * n + nc;
            if (!used[static_cast<size_t>(ni)] && dfs(ni, pos + 1)) {
                return true;
            }
        }
        used[static_cast<size_t>(cellIdx)] = false;
        return false;
    };
    for (int i = 0; i < n * n; ++i) {
        if (dfs(i, 0)) return true;
    }
    return false;
}

void MiniGameManager::getEraserTileSize(char ch, int& outW, int& outH) {
    outW = 18;
    outH = 34;
    std::string rel = eraserTileRelPath(ch);
    if (!rel.empty()) {
        fileTex(rel, &outW, &outH);
    }
}

int MiniGameManager::getEraserStartX() {
    int totalW = 0;
    for (char c : m_eraserTiles) {
        int tw = 18, th = 34;
        getEraserTileSize(c, tw, th);
        totalW += tw;
    }
    if (totalW <= 265) return 30;
    return std::max(8, (316 - totalW) / 2);
}

int MiniGameManager::getEraserTileX(int idx) {
    int curX = getEraserStartX();
    for (int i = 0; i < idx && i < static_cast<int>(m_eraserTiles.size()); ++i) {
        int tw = 18, th = 34;
        getEraserTileSize(m_eraserTiles[static_cast<size_t>(i)], tw, th);
        curX += tw;
    }
    return curX;
}

int MiniGameManager::getEraserTileAt(int lx, int ly) {
    if (lx <= 0 || lx >= 320 || ly <= 153 || ly >= 203) return -1;
    int curX = getEraserStartX();
    for (int i = 0; i < static_cast<int>(m_eraserTiles.size()); ++i) {
        int tw = 18, th = 34;
        getEraserTileSize(m_eraserTiles[static_cast<size_t>(i)], tw, th);
        int leftBound = (i == 0) ? std::max(0, curX - 6) : curX;
        if (lx >= leftBound && lx < curX + tw) return i;
        curX += tw;
    }
    return -1;
}

void MiniGameManager::generateBasketChoicesForCurrentBlank() {
    if (m_basketBlankCursor < 0 ||
        m_basketBlankCursor >= static_cast<int>(m_basketBlankPositions.size())) {
        return;
    }
    int pos = m_basketBlankPositions[static_cast<size_t>(m_basketBlankCursor)];
    if (pos < 0 || pos >= static_cast<int>(m_sportsWord.size())) return;
    char target = m_sportsWord[static_cast<size_t>(pos)];
    bool isUpper = (target >= 'A' && target <= 'Z');
    char base = isUpper ? 'A' : 'a';
    uint32_t seed = m_rng();
    m_basketCorrectChoice = static_cast<int>(seed & 3u);
    for (int i = 0; i < 4; ++i) {
        if (i == m_basketCorrectChoice) {
            m_basketChoices[static_cast<size_t>(i)] = target;
        } else {
            uint32_t idx = (static_cast<uint32_t>(i) * 10u + seed) % 26u;
            char c = static_cast<char>(base + idx);
            if (c == target) {
                c = static_cast<char>(base + ((idx + 1u) % 26u));
            }
            m_basketChoices[static_cast<size_t>(i)] = c;
        }
    }
}

std::vector<CwjlWord> MiniGameManager::collectWordPool(const CwjlLesson& lesson) const {
    std::vector<CwjlWord> pool;
    if (!m_host.dict) return pool;
    pool = m_host.dict->loadLessonWords(lesson);

    if (pool.size() < 12 && !m_host.dict->grades().empty()) {
        const auto& grade = m_host.dict->grades()[static_cast<size_t>(std::clamp(
            m_gradeIdx, 0, static_cast<int>(m_host.dict->grades().size()) - 1))];
        for (const auto& sib : grade.lessons) {
            if (sib.firstWordId == lesson.firstWordId) continue;
            auto extra = m_host.dict->loadLessonWords(sib);
            for (auto& w : extra) {
                bool dup = false;
                for (const auto& ex : pool) {
                    if (ex.id == w.id || ex.word == w.word) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) pool.push_back(std::move(w));
                if (pool.size() >= 16) break;
            }
            if (pool.size() >= 16) break;
        }
    }
    return pool;
}

void MiniGameManager::beginPlaying() {
    const CwjlLesson* lessonPtr = currentLesson();
    if (!lessonPtr) return;
    const CwjlLesson& lesson = *lessonPtr;

    m_pool = collectWordPool(lesson);
    if (m_pool.empty()) return;

    if (isSchoolVenue(m_venue)) {
        pickRandomSchoolSubMode();
    }

    m_qIndex = 0;
    m_correctCount = 0;
    m_score = 0;
    m_rewardGranted = false;
    m_inFeedback = false;
    m_feedbackTimer = 0.0;
    m_inExciseResult = false;
    m_exciseShowCard = false;
    m_lastGoldEarned = 0;
    m_lastExpEarned = 0;
    m_lastPotentialEarned = 0;
    m_lastCupsEarned = 0;
    m_lastMedalsEarned = 0;
    m_resultTab = 0;
    m_resultScroll = 0;
    m_swimPoolScrollPx = 0;
    m_swimPetX = 20;
    m_swimRivalX = 68;

    std::vector<CwjlWord> primary = m_host.dict->loadLessonWords(lesson);
    if (primary.empty()) primary = m_pool;

    // 1:1 with StudySelectLessonWnd::forward & ContestSelectLessonWnd::generateWordQueue:
    // include all words in the lesson in order (no truncation to 5/8/10)
    m_roundWords.clear();
    if (m_reviewMode && !m_pendingReviewWordIds.empty()) {
        m_skipWords.clear();
        for (uint32_t wid : m_pendingReviewWordIds) {
            CwjlWord w;
            if (m_host.dict->readWord(wid, w)) {
                m_roundWords.push_back(std::move(w));
            }
        }
        m_pendingReviewWordIds.clear();
        if (m_roundWords.empty()) m_roundWords = std::move(primary);
    } else if (!m_editWordSkipped.empty() && m_editWordSkipped.size() == primary.size()) {
        m_skipWords.clear();
        for (size_t i = 0; i < primary.size(); ++i) {
            if (m_editWordSkipped[i]) m_skipWords.push_back(primary[i]);
            else m_roundWords.push_back(primary[i]);
        }
        m_editWordSkipped.clear();
        if (m_roundWords.empty()) m_roundWords = std::move(primary);
    } else if (isArenaVenue(m_venue) && m_submode == 0 && m_host.lsrWordStates) {
        m_skipWords.clear();
        for (const auto& w : primary) {
            if (getWordStateCopy(w.id).practiceNum > 0) {
                m_roundWords.push_back(w);
            }
        }
        if (m_roundWords.empty()) {
            m_roundWords = primary;
        }
    } else {
        m_skipWords.clear();
        m_roundWords = std::move(primary);
    }

    m_totalQuestions = static_cast<int>(m_roundWords.size());
    m_records.clear();
    m_records.resize(m_roundWords.size());

    m_stage = MiniGameStage::Playing;
    setupRound();
}

void MiniGameManager::setupRound() {
    m_inFeedback = false;
    m_feedbackTimer = 0.0;
    m_inExciseResult = false;
    m_exciseShowCard = false;
    m_chosenOptIdx = -1;
    m_typedText.clear();
    m_musicKeyFlash = -1;
    m_musicFlashTimer = 0.0;
    m_musicMistakes = 0;
    m_musicMouseDown = false;
    m_musicPressedKeys.clear();
    m_musicReplayMode = 0;
    m_musicReplayAccum = 0.0;
    m_musicManualTick = 0;
    m_musicManualIdx = 0;
    m_musicCursor = -1;
    m_musicKeys.fill('\0');
    m_drumJudge = 0;
    m_drumJudgeTimer = 0.0;
    m_drumScrollMs = 0;
    m_drumTickAccum = 0.0;
    m_drumRolling = false;
    m_drumMouseDown = false;
    m_lineCells.clear();
    m_lineSegments.clear();
    m_lineVisited.clear();
    m_lineLastCell = -1;
    m_linePrevX = 0;
    m_linePrevY = 0;
    m_lineDragging = false;
    m_lineMoved = false;
    m_lineJudge = 0;
    m_lineResultRight = false;
    m_lineResultTimer = 0.0;
    m_eraserTargetWord.clear();
    m_eraserTiles.clear();
    m_eraserSelectedIdx = -1;
    m_eraserDragging = false;
    m_eraserMoved = false;
    m_eraserMaxDistSq = 0;
    m_eraserSmearRects.clear();
    m_eraserJudgePhase = 0;
    m_eraserJudgeRight = false;
    m_eraserJudgeTimer = 0.0;
    m_basketState = 20;
    m_basketBlankPositions.clear();
    m_basketBlankCursor = 0;
    m_basketMoveY = 227;
    m_basketTickAccum = 0.0;
    m_basketBlinkTick = 0;
    m_basketBallX = 120;
    m_basketBallY = 200;
    m_basketBallRising = true;
    m_basketShotRight = false;
    m_basketResultTick = 0;
    m_baseState = 0;
    m_baseDisplay.clear();
    m_baseCutChunk.clear();
    m_baseCutGap = 0;
    m_baseAimLane = -1;
    m_baseAiming = false;
    m_baseFlightLane = 0;
    m_baseBallX = 137;
    m_baseBallY = 180;
    m_baseTextX = 142;
    m_baseTextY = 210;
    m_baseShotRight = false;
    m_baseTickAccum = 0.0;
    m_baseResultTick = 0;
    m_explLines.clear();
    m_explPage = 0;
    destroyWordPicTex();

    if (m_venue == VenueKind::HornorRoom) return;
    // BaseGameWindow::do_next_word (BaseGameWindow.c:135-145, 2925-2928): skip words with length > 12
    if (m_venue == VenueKind::SportsGame && m_schoolSub == SchoolSubMode::Baseball) {
        while (m_qIndex < m_totalQuestions &&
               m_roundWords[static_cast<size_t>(m_qIndex)].word.size() > 12) {
            ++m_qIndex;
        }
    }
    if (m_qIndex >= m_totalQuestions) {
        finishGameSession();
        return;
    }

    const CwjlWord& cur = m_roundWords[static_cast<size_t>(m_qIndex)];
    m_targetAlpha = normalizeAlphaWord(cur.word);
    if (m_targetAlpha.empty()) m_targetAlpha = "word";

    int wrapW = 212;
    if (m_venue == VenueKind::ShotGame) wrapW = 213;
    else if (m_venue == VenueKind::BalanceGame) wrapW = 190;
    else if (isSchoolVenue(m_venue)) wrapW = 212;
    m_explLines = wrapUtf8Text(cur.explanationUtf8, wrapW, 11);

    if (m_venue == VenueKind::ShotGame) {
        loadWordPicTex(cur.id);
        std::string targetWord = trimAsciiWs(cur.word);
        if (targetWord.empty()) targetWord = m_targetAlpha;

        m_options.fill(std::string{});
        m_correctOptIdx = static_cast<int>(m_rng() % 3u);
        m_options[static_cast<size_t>(m_correctOptIdx)] = targetWord;
        m_chosenOptIdx = -1;

        std::string optA, optB;
        getShotOptionWords(m_qIndex, cur, optA, optB);
        int dIdx = 0;
        for (int i = 0; i < 3; ++i) {
            if (m_options[static_cast<size_t>(i)].empty()) {
                m_options[static_cast<size_t>(i)] = (dIdx == 0) ? optA : optB;
                ++dIdx;
            }
        }

        // 1:1 with ShotGameWnd::doWord (ShotGameWnd.c:655-673): 3-tier bold font sizing (24 / 16 / 12) <= 160px
        m_shotOptFontSize = 12;
        if (m_host.text) {
            auto fitsAll = [&](int pt) {
                for (int i = 0; i < 3; ++i) {
                    int w = 0, h = 0;
                    m_host.text->measureText(m_options[static_cast<size_t>(i)], pt, true, 0, w, h);
                    if (w > 160) return false;
                }
                return true;
            };
            if (fitsAll(24)) m_shotOptFontSize = 24;
            else if (fitsAll(16)) m_shotOptFontSize = 16;
        }

        int diffBase = (m_difficulty == 0) ? 5 : (m_difficulty == 1 ? 10 : 5);
        m_shotState0Ticks = 7;
        m_shotState1Ticks = diffBase * 5;
        m_shotState2Ticks = 10;
        m_shotState = 0;
        m_shotTick = 0;
        m_shotTickAccum = 0.0;
        m_shotActorSprite = 0xB2;
        m_shotPetX = 16;
        m_shotStartX = 16;
        m_shotDistX = 0;
        m_readyStarted = true;

        m_shotCanSound = (m_host.sysDict && m_host.sysDict->canSound(cur.word));
        if (m_shotCanSound && m_host.onPlayWordSound) {
            m_host.onPlayWordSound(cur.word);
        }
        return;
    }

    if (m_venue == VenueKind::SwimGame) {
        // 1:1 with SwimGameWnd::doWord (SwimGameWnd.c:483-540)
        std::string rawEx = (cur.hasExample && !cur.exampleUtf8.empty())
                                ? trimAsciiWs(cur.exampleUtf8)
                                : trimAsciiWs(cur.word);
        std::string enEx = trimChineseUtf8(rawEx);
        std::string word = trimAsciiWs(cur.word);
        if (word.empty()) word = m_targetAlpha;

        size_t foundPos = findCaseInsensitiveAscii(enEx, word);
        if (foundPos == std::string::npos) {
            m_swimTargetWord = word;
            m_swimExamplePrefix.clear();
            m_swimExampleSuffix.clear();
        } else {
            m_swimTargetWord = enEx.substr(foundPos, word.size());
            m_swimExamplePrefix = enEx.substr(0, foundPos);
            m_swimExampleSuffix = enEx.substr(foundPos + word.size());
        }

        m_typedText.clear();
        refreshSwimDisplayExample(false);
        m_swimBtnCount = 0;
        m_swimBtnOffset = 0;
        m_swimButtons.fill('\0');
        generateSwimButtons();

        int poolW = 640, poolH = 240;
        nsrTex(0xA8, &poolW, &poolH);
        m_swimScrollMax = std::max(1, poolW - 320);

        int secPerChar = (m_difficulty == 0) ? 5 : (m_difficulty == 1 ? 3 : 2);
        m_swimState1Ticks = std::max(10, static_cast<int>(m_swimTargetWord.size()) * secPerChar * 10);
        m_swimState2Ticks = 20;
        m_swimTick = 0;
        m_swimTickAccum = 0.0;
        m_swimPoolScrollPx = 0;
        m_swimRivalX = 68;
        m_swimPetX = 20;
        m_swimState = 1;
        m_swimWon = false;
        m_readyStarted = true;

        m_swimCanSound = (m_host.sysDict && m_host.sysDict->canSound(cur.word));
        if (m_swimCanSound && m_host.onPlayWordSound) {
            m_host.onPlayWordSound(cur.word);
        }
        return;
    }

    if (m_venue == VenueKind::BalanceGame) {
        // 1:1 with BalanceWnd::Run (BalanceWnd.c:829-914)
        if (m_qIndex == 0) {
            m_balanceBgBaseScrollX = 0;
            m_balanceBgScrollX = 0;
        } else if (m_qIndex == m_totalQuestions - 1) {
            m_balanceBgBaseScrollX = 327;
            m_balanceBgScrollX = 327;
        } else {
            m_balanceBgBaseScrollX = 79;
            m_balanceBgScrollX = 79;
        }

        m_balanceTargetWord = trimAsciiWs(cur.word);
        if (m_balanceTargetWord.empty()) m_balanceTargetWord = m_targetAlpha;
        m_balanceTiles = m_balanceTargetWord;
        int extra = (m_difficulty == 0) ? 1 : (m_difficulty == 1 ? 2 : 3);
        for (int e = 0; e < extra; ++e) {
            char ch = static_cast<char>('a' + (m_rng() % 26u));
            size_t len = m_balanceTiles.size();
            size_t pos = (len > 0) ? (m_rng() % len) : 0;
            m_balanceTiles.insert(m_balanceTiles.begin() + static_cast<ptrdiff_t>(pos), ch);
        }

        m_balanceState = 0;
        m_balanceObsVis = 0;
        m_balanceWordMode = 0;
        m_balanceHandVisible = 0;
        m_balanceEraserMode = 0;
        m_balanceResult = 0;
        m_balanceSelectedIdx = -1;
        m_balanceEraseRects.clear();
        m_balanceTick = 0;
        m_balanceMaxTicks = 70;
        m_balanceTickAccum = 0.0;
        m_balanceWaitingNext = false;
        m_balancePostDelay = 0.0;
        m_balanceHitPlayed = false;
        m_balanceEraserFlashTimer = 0.0;

        m_balanceOpIdx = static_cast<int>(m_rng() % 4u);
        int petW = 40, petH = 40;
        int walkStage = std::clamp((m_host.petLevel - 1) / 10 + 1, 1, 3);
        std::string petRel = "icons/walk_animation/pet" +
                             std::to_string(std::clamp(m_host.petSpecies, 1, 3)) +
                             "_level_" + std::to_string(walkStage) + "_right_1.png";
        fileTex(petRel, &petW, &petH);
        int rivalW = 36, rivalH = 36;
        fileTex("icons/balance/pet_op0.png", &rivalW, &rivalH);
        int botW = 28, botH = 28;
        fileTex(kBalanceObsPaths[m_balanceOpIdx][0], &botW, &botH);
        int topW = 28, topH = 28;
        fileTex(kBalanceObsPaths[m_balanceOpIdx][1], &topW, &topH);

        m_balancePetX = 24;
        m_balancePetY = 130 - petH;
        m_balanceRivalX = 53;
        m_balanceRivalY = 88 - rivalH;
        m_balanceObsDeltaX = (rivalW - petW) + 29;
        m_balanceObsTopStartX = 305 - topW;
        m_balanceObsTopX = m_balanceObsTopStartX;
        m_balanceObsTopY = 88 - topH;
        m_balanceObsBotX = m_balanceObsTopX - m_balanceObsDeltaX;
        m_balanceObsBotY = 130 - botH;
        m_balanceObsTravelDist = m_balanceObsTopStartX - (m_balanceRivalX + rivalW);

        m_readyStarted = true;
        m_balanceCanSound = (m_host.sysDict && m_host.sysDict->canSound(cur.word));
        if (m_balanceCanSound && m_host.onPlayWordSound) {
            m_host.onPlayWordSound(cur.word);
        }
        return;
    }

    // School venues start with ReadyGo (or immediately start for Music/Drum/Line/Basket/Base)
    m_readyStarted = false;

    if (m_venue == VenueKind::MusicGame) {
        if (m_host.onStopGameSound) m_host.onStopGameSound();
        if (m_schoolSub == SchoolSubMode::Piano) {
            // 1:1 with MusicianMainWnd::RefreshWord (MusicianMainWnd.c:394-524)
            m_musicPressedKeys.clear();
            m_musicReplayMode = 0;
            m_musicReplayAccum = 0.0;
            m_musicManualTick = 0;
            m_musicManualIdx = 0;
            m_musicCursor = -1;
            m_musicKeys.fill('\0');
            m_musicMistakes = 0;

            m_musicTrackIdx = static_cast<int>(m_rng() % 5u);
            m_musicTimeInfo = parseTimeInfoFile("icons/Musician/pianomusic" +
                                                std::to_string(m_musicTrackIdx + 1) + ".ti");
            m_musicMp3RelPath = "icons/Musician/pianomusic" + std::to_string(m_musicTrackIdx + 1) + ".mp3";

            std::string word = trimAsciiWs(cur.word);
            if (word.empty()) word = m_targetAlpha;
            buildColorTextChain(m_musicUpperChain, word, 26, 122, 270, 1);
            if (findFirstChainAlphaPos(m_musicUpperChain) < 0) {
                word = m_targetAlpha;
                buildColorTextChain(m_musicUpperChain, word, 26, 122, 270, 1);
            }
            buildColorTextChain(m_musicLowerChain, word, 26, 145, 270, 0);

            m_musicRelCategoryUtf8.clear();
            m_musicRelWord.clear();
            if (m_host.dict) {
                struct RelSlot {
                    const std::vector<CwjlRelatedWord>* bucket;
                    const char* label;
                };
                const RelSlot slots[4] = {
                    {&cur.tongYinWords, "同音词"},
                    {&cur.jinYiWords, "近义词"},
                    {&cur.xingJinWords, "形近词"},
                    {&cur.fanYiWords, "反义词"},
                };
                for (const auto& sl : slots) {
                    if (!sl.bucket->empty()) {
                        std::string rw = trimAsciiWs(m_host.dict->resolveRelatedWord(sl.bucket->front()));
                        if (!rw.empty()) {
                            m_musicRelCategoryUtf8 = sl.label;
                            m_musicRelWord = rw;
                            break;
                        }
                    }
                }
            }
            if (!m_musicRelCategoryUtf8.empty() && !m_musicRelWord.empty()) {
                appendColorTextChainAt(m_musicUpperChain, 206, 26, 122, 270, m_musicRelWord, 1);
                appendColorTextChainAt(m_musicLowerChain, 206, 26, 145, 270, m_musicRelWord, 0);
            }

            m_musicCanSound = (m_host.sysDict && m_host.sysDict->canSound(cur.word));
            if (m_musicCanSound && m_host.onPlayWordSound) {
                m_host.onPlayWordSound(cur.word);
            }
        } else {
            // 1:1 with DrumMainWnd::RefreshWord (DrumMainWnd.c:205-244)
            m_drumExample = trimChineseDrumAscii(cur.exampleUtf8);
            if (m_drumExample.empty()) {
                m_drumExample = trimAsciiWs(cur.word);
            }
            buildColorTextChain(m_drumChain, m_drumExample, 48, 124, 250, 5);
            m_drumNotes.clear();
            m_drumScrollMs = 0;
            m_drumTickAccum = 0.0;
            m_drumRolling = false;
            m_drumMouseDown = false;
            m_drumJudge = 0;
            m_drumJudgeTimer = 0.0;

            m_drumCanSound = (m_host.sysDict && m_host.sysDict->canSound(cur.word));
            if (m_drumCanSound && m_host.onPlayWordSound) {
                m_host.onPlayWordSound(cur.word);
            }
        }
        return;
    }

    if (m_venue == VenueKind::CultureGame) {
        std::string rawWord;
        for (char c : trimAsciiWs(cur.word)) {
            if (isSupportedWordTileChar(c)) rawWord.push_back(c);
        }
        if (rawWord.empty()) rawWord = m_targetAlpha;

        bool allUpper = !rawWord.empty();
        for (char c : rawWord) {
            if (!(c >= 'A' && c <= 'Z')) {
                allUpper = false;
                break;
            }
        }
        const char alphaBase = allUpper ? 'A' : 'a';

        if (m_schoolSub == SchoolSubMode::Line) {
            loadWordPicTex(cur.id);
            if (rawWord.size() > 25) rawWord.resize(25);
            m_lineTargetWord = rawWord;
            int len = static_cast<int>(m_lineTargetWord.size());
            m_lineGridN = (len < 8) ? 3 : (len < 15 ? 4 : 5);
            int totalCells = m_lineGridN * m_lineGridN;

            // 1:1 with game_line_view::word_rectify (game_line_view.c:546-575): fill remaining slots with unique distractors
            std::string gridChars = m_lineTargetWord;
            int attempts = 0;
            while (static_cast<int>(gridChars.size()) < totalCells) {
                char cand = static_cast<char>(alphaBase + (m_rng() % 26u));
                if (gridChars.find(cand) == std::string::npos || attempts >= 64) {
                    gridChars.push_back(cand);
                    attempts = 0;
                } else {
                    ++attempts;
                }
            }

            // 1:1 with game_line_view::Init_window (game_line_view.c:2089-7822):
            // 8-orientation Hamiltonian snake path so consecutive word letters are always orthogonally adjacent
            uint32_t dir = static_cast<uint32_t>(m_rng()) & 7u;
            bool vertical = (dir & 1u) != 0;
            bool flipMajor = (dir & 2u) != 0;
            bool flipMinor = (dir & 4u) != 0;
            std::string board(static_cast<size_t>(totalCells), 'a');
            for (int k = 0; k < totalCells; ++k) {
                int major = k / m_lineGridN;
                int minor = k % m_lineGridN;
                if ((major & 1) != 0) minor = (m_lineGridN - 1) - minor;
                if (flipMajor) major = (m_lineGridN - 1) - major;
                if (flipMinor) minor = (m_lineGridN - 1) - minor;
                int r = vertical ? minor : major;
                int c = vertical ? major : minor;
                board[static_cast<size_t>(r * m_lineGridN + c)] = gridChars[static_cast<size_t>(k)];
            }

            // Board rect (148, 65, 120, 120) per game_line_view::paintRect (0x94, 0x41, 0x78, 0x78)
            int cellW = 120 / m_lineGridN;
            int cellH = 120 / m_lineGridN;
            m_lineCells.reserve(static_cast<size_t>(totalCells));
            for (int r = 0; r < m_lineGridN; ++r) {
                for (int c = 0; c < m_lineGridN; ++c) {
                    char ch = board[static_cast<size_t>(r * m_lineGridN + c)];
                    m_lineCells.push_back(LineCell{ch, 148 + c * cellW, 65 + r * cellH, cellW, cellH});
                }
            }
            m_lineVisited.assign(static_cast<size_t>(totalCells), false);
        } else {
            // 1:1 with eraser_bas_view::word_rectify (eraser_bas_view.c:800-850): 1 or 2 distractors
            m_eraserTargetWord = rawWord;
            m_eraserTiles = m_eraserTargetWord;
            int extra = static_cast<int>(m_rng() & 1u) + 1;
            for (int e = 0; e < extra; ++e) {
                char ch = static_cast<char>(alphaBase + (m_rng() % 26u));
                size_t pos = m_eraserTiles.empty() ? 0 : (m_rng() % (m_eraserTiles.size() + 1));
                m_eraserTiles.insert(m_eraserTiles.begin() + static_cast<ptrdiff_t>(pos), ch);
            }
        }
        if (m_host.onPlayWordSound && (!m_host.sysDict || m_host.sysDict->canSound(cur.word))) {
            m_host.onPlayWordSound(cur.word);
        }
        return;
    }

    if (m_venue == VenueKind::SportsGame) {
        m_sportsWord = trimAsciiWs(cur.word);
        if (m_sportsWord.empty()) m_sportsWord = m_targetAlpha;

        if (m_schoolSub == SchoolSubMode::Basket) {
            // 1:1 with BasketGameWindow::deal_input_word (BasketGameWindow.c:410-573)
            std::vector<int> idx;
            for (int i = 0; i < static_cast<int>(m_sportsWord.size()); ++i) {
                if (isAsciiAlphaChar(m_sportsWord[static_cast<size_t>(i)])) {
                    idx.push_back(i);
                }
            }
            if (idx.empty()) {
                m_sportsWord = m_targetAlpha;
                idx.resize(m_sportsWord.size());
                std::iota(idx.begin(), idx.end(), 0);
            }
            int len = static_cast<int>(idx.size());
            int blanks = (len < 6) ? 1 : (len < 11 ? 2 : 3);
            blanks = std::min(blanks, std::max(1, len));
            std::shuffle(idx.begin(), idx.end(), m_rng);
            idx.resize(static_cast<size_t>(blanks));
            std::sort(idx.begin(), idx.end());
            m_basketBlankPositions = std::move(idx);
            m_basketBlankCursor = 0;
            m_basketState = 20;
            m_basketMoveY = 227;
            generateBasketChoicesForCurrentBlank();
        } else {
            // 1:1 with BaseGameWindow::deal_input_word (BaseGameWindow.c:423-454)
            int len = static_cast<int>(m_sportsWord.size());
            int cutLen = (len <= 10) ? 1 : (len == 11 ? 2 : 3);
            cutLen = std::min(cutLen, std::max(1, len));
            int maxStart = std::max(0, len - cutLen);
            m_baseCutGap = (maxStart > 0) ? static_cast<int>(m_rng() % static_cast<uint32_t>(maxStart + 1)) : 0;
            m_baseCutChunk = m_sportsWord.substr(static_cast<size_t>(m_baseCutGap), static_cast<size_t>(cutLen));
            m_baseDisplay = m_sportsWord.substr(0, static_cast<size_t>(m_baseCutGap)) +
                            m_sportsWord.substr(static_cast<size_t>(m_baseCutGap + cutLen));
            m_baseState = 0;
            m_baseAimLane = -1;
            m_baseAiming = false;
        }
        if (m_host.onPlayWordSound && (!m_host.sysDict || m_host.sysDict->canSound(cur.word))) {
            m_host.onPlayWordSound(cur.word);
        }
    }
}

void MiniGameManager::finishWordRound(bool wasCorrect, bool skipped, bool showExcisePopup) {
    WordRecordEntry rec;
    if (m_qIndex < static_cast<int>(m_roundWords.size())) {
        const CwjlWord& cur = m_roundWords[static_cast<size_t>(m_qIndex)];
        rec.wordId = cur.id;
        rec.word = cur.word;
        rec.explanationUtf8 = cur.explanationUtf8;
        if (wasCorrect) {
            if (const CwjlLesson* lesson = currentLesson()) {
                LsrWordState st = getWordStateCopy(cur.id);
                rec.gold = lsrCalIdGold(*lesson, st);
                rec.exp = isSchoolVenue(m_venue) ? lsrCalIdExp(*lesson, st, m_reviewMode) : 0;
            }
        }
    }
    rec.answered = true;
    rec.passed = wasCorrect;
    rec.skipped = skipped;

    // Ensure repeated calls for the same question replace cleanly during redo
    if (m_qIndex >= static_cast<int>(m_records.size())) {
        m_records.resize(static_cast<size_t>(m_qIndex) + 1u);
    }
    m_records[static_cast<size_t>(m_qIndex)] = rec;

    if (wasCorrect) {
        ++m_correctCount;
        m_score += 20;
    }

    m_lastAnswerCorrect = wasCorrect;
    if (skipped && isSchoolVenue(m_venue)) {
        m_inExciseResult = false;
        m_exciseShowCard = false;
        m_inFeedback = false;
        ++m_qIndex;
        setupRound();
    } else if (showExcisePopup && isSchoolVenue(m_venue)) {
        m_inExciseResult = true;
        m_exciseShowCard = false;
        m_inFeedback = false;
    } else if (m_venue == VenueKind::ShotGame || m_venue == VenueKind::SwimGame ||
               m_venue == VenueKind::BalanceGame) {
        // Arena state machines own post-answer animation and round advancement
        m_inFeedback = false;
    } else {
        m_inFeedback = true;
        m_feedbackTimer = 0.85;
    }
}

void MiniGameManager::commitPendingPianoReplayIfAny() {
    if (m_venue == VenueKind::MusicGame && m_schoolSub == SchoolSubMode::Piano && m_musicReplayMode != 0) {
        bool passed = (m_musicReplayMode == 1);
        m_musicReplayMode = 0;
        if (m_host.onStopGameSound) m_host.onStopGameSound();
        finishWordRound(passed, false, false);
        m_inFeedback = false;
    }
}

void MiniGameManager::advanceFromExcise(int action) {
    m_inExciseResult = false;
    m_exciseShowCard = false;
    if (action == 0) {
        // Undo last round's tally so redo re-scores cleanly
        if (m_lastAnswerCorrect && m_correctCount > 0) --m_correctCount;
        if (m_qIndex >= 0 && m_qIndex < static_cast<int>(m_records.size())) {
            m_records[static_cast<size_t>(m_qIndex)].answered = false;
        }
        setupRound();
        return;
    }
    if (action == 1) {
        m_inExciseResult = true;
        m_exciseShowCard = true;
        m_wordCardTab = 0;
        if (m_qIndex < static_cast<int>(m_roundWords.size())) {
            const CwjlWord& cw = m_roundWords[static_cast<size_t>(m_qIndex)];
            loadWordPicTex(cw.id);
            if (m_host.onPlayWordSound) {
                m_host.onPlayWordSound(cw.word);
            }
        }
        return;
    }
    ++m_qIndex;
    setupRound();
}

void MiniGameManager::closeWordCardFromExcise() {
    // 1:1 with WordQueue::markAnswerStatus (WordQueue.c:745-754):
    // after WordCardWnd closes, status==1 advances (return 2), else redoes (return 0)
    if (m_host.onStopWordSound) m_host.onStopWordSound();
    advanceFromExcise(m_lastAnswerCorrect ? 2 : 0);
}

void MiniGameManager::triggerExcisePopupForTest(bool wasCorrect) {
    if (!m_active || m_stage != MiniGameStage::Playing) return;
    m_readyStarted = true;
    finishWordRound(wasCorrect, false, true);
}

void MiniGameManager::openWordCardFromExciseForTest() {
    if (m_inExciseResult && !m_exciseShowCard) {
        advanceFromExcise(1);
    }
}

void MiniGameManager::closeWordCardFromExciseForTest() {
    if (m_inExciseResult && m_exciseShowCard) {
        closeWordCardFromExcise();
    }
}

void MiniGameManager::finishGameSession() {
    if (m_host.onStopWordSound) m_host.onStopWordSound();
    if (m_host.onStopGameSound) m_host.onStopGameSound();
    m_musicReplayMode = 0;
    m_drumRolling = false;
    m_stage = MiniGameStage::Result;
    if (m_rewardGranted) return;
    m_rewardGranted = true;

    const CwjlLesson* lesson = currentLesson();
    int totalGold = 0;
    int totalExp = 0;
    int totalPotential = 0;
    int contestWordsDelta = 0;
    int schoolWordsDelta = 0;

    if (isSchoolVenue(m_venue)) {
        // 1:1 with WordQueueSchoolRecordWnd (WordQueueSchoolRecordWnd.c:386-408)
        for (auto& r : m_records) {
            if (!r.answered || !r.passed) continue;
            LsrWordState localState;
            LsrWordState& st = m_host.lsrWordStates ? (*m_host.lsrWordStates)[r.wordId] : localState;
            if (st.practiceNum == 0) {
                ++schoolWordsDelta;
            }
            r.gold = lesson ? lsrCalIdGold(*lesson, st) : 0;
            totalGold += r.gold;
            if (st.practiceNum == 0 || m_reviewMode) {
                r.exp = lesson ? lsrCalIdExp(*lesson, st, m_reviewMode) : 0;
                totalExp += r.exp;
                lsrIncPracticeNum(st, m_reviewMode);
            } else {
                r.exp = 0;
            }
        }
    } else {
        // 1:1 with WordQueueContestRecordWnd (WordQueueContestRecordWnd.c:318-330)
        for (auto& r : m_records) {
            if (!r.answered || !r.passed) continue;
            LsrWordState localState;
            LsrWordState& st = m_host.lsrWordStates ? (*m_host.lsrWordStates)[r.wordId] : localState;
            int pot = lsrTakePotentialPoint(st);
            if (pot != 0) {
                ++contestWordsDelta;
                totalPotential += pot;
            }
            r.gold = lesson ? lsrCalIdGold(*lesson, st) : 0;
            r.exp = 0;
            totalGold += r.gold;
        }
    }

    m_lastGoldEarned = totalGold;
    m_lastExpEarned = totalExp;
    m_lastPotentialEarned = totalPotential;
    m_lastCupsEarned = contestWordsDelta;
    m_lastMedalsEarned = schoolWordsDelta;
    if (m_host.onReward) {
        m_host.onReward(totalGold, totalExp, totalPotential, contestWordsDelta, schoolWordsDelta, m_correctCount);
    }
}

// 1:1 with NsrFile::cal_best_score (NsrFile.c:24-72)
int MiniGameManager::calBestScoreForTest(int rightCnt, int totalCnt) {
    if (totalCnt <= 0) return 5;
    int pct = (rightCnt * 100) / totalCnt;
    if (totalCnt < 6) {
        if (pct > 59) return 4;
    } else if (totalCnt < 11) {
        if (pct > 79) return 3;
        if (pct > 59) return 4;
    } else if (totalCnt < 16) {
        if (pct > 89) return 2;
        if (pct > 79) return 3;
        if (pct > 59) return 4;
    } else {
        if (pct > 89) return 1;
        if (pct > 79) return 2;
        if (pct > 59) return 3;
        if (pct > 39) return 4;
    }
    return 5;
}

std::string MiniGameManager::loadHelpSectionUtf8(const std::string& tagUtf8) const {
    if (!m_host.loadFileBytes) return {};
    std::vector<uint8_t> raw = m_host.loadFileBytes("help.txt");
    if (raw.empty()) return {};
    std::string full = gbkBytesToUtf8(raw);
    size_t pos = full.find(tagUtf8);
    if (pos == std::string::npos) return {};
    size_t start = full.find('\n', pos);
    if (start == std::string::npos) return {};
    ++start;
    size_t end = start;
    while (end < full.size()) {
        size_t lineEnd = full.find('\n', end);
        size_t nextStart = (lineEnd == std::string::npos) ? full.size() : (lineEnd + 1);
        std::string line = full.substr(end, (lineEnd == std::string::npos) ? std::string::npos : (lineEnd - end));
        if (!line.empty() && line.front() == '[') {
            break;
        }
        end = nextStart;
    }
    std::string section = full.substr(start, end - start);
    std::string normalized;
    normalized.reserve(section.size());
    for (char c : section) {
        if (c != '\r') normalized.push_back(c);
    }
    while (!normalized.empty() && normalized.back() == '\n') {
        normalized.pop_back();
    }
    return normalized;
}

std::string MiniGameManager::activeHelpTag() const {
    if (m_stage == MiniGameStage::SelectGrade) return "[学园选年级]";
    if (m_stage == MiniGameStage::SelectLesson && isSchoolVenue(m_venue)) return "[学园选课]";
    if (m_stage == MiniGameStage::ReviewSelectLesson) return "[复习选课]";
    if (m_stage == MiniGameStage::Result && isSchoolVenue(m_venue)) return "[学园成绩]";
    if (m_stage == MiniGameStage::Playing) {
        if (m_venue == VenueKind::ShotGame) return "[趣味射击]";
        if (m_venue == VenueKind::SwimGame) return "[花样游泳]";
        if (m_venue == VenueKind::BalanceGame) return "[平衡木]";
    }
    return {};
}

void MiniGameManager::openHelpForCurrentStage() {
    std::string tag = activeHelpTag();
    if (tag.empty()) return;
    if (!m_host.helpTxtPath.empty() && m_helpPopup.open(m_host.helpTxtPath, tag, m_host.text)) {
        return;
    }
    std::string body = loadHelpSectionUtf8(tag);
    if (!body.empty()) {
        m_helpPopup.openText(body, m_host.text);
    }
}

std::string MiniGameManager::currentHelpTextForTest() const {
    if (m_helpPopup.isOpen() && !m_helpPopup.bodyUtf8().empty()) {
        return m_helpPopup.bodyUtf8();
    }
    std::string tag = activeHelpTag();
    if (!tag.empty()) {
        std::string sec = loadHelpSectionUtf8(tag);
        if (!sec.empty()) return sec;
    }
    return {};
}

std::vector<std::pair<std::string, std::string>> MiniGameManager::buildSchoolResultRows(
    int tab, int& outWrongCnt, int& outPassCnt, int& outSkipCnt) const {
    outWrongCnt = 0;
    outPassCnt = 0;
    outSkipCnt = static_cast<int>(m_skipWords.size());
    std::vector<std::pair<std::string, std::string>> rows;
    if (tab == 2) {
        for (const auto& sw : m_skipWords) {
            rows.emplace_back(sw.word, "");
        }
    }
    for (const auto& r : m_records) {
        if (!r.answered) continue;
        if (r.skipped) ++outSkipCnt;
        else if (r.passed) ++outPassCnt;
        else ++outWrongCnt;

        if (tab == 0 && !r.passed && !r.skipped) rows.emplace_back(r.word, "");
        else if (tab == 1 && r.passed) rows.emplace_back(r.word, "");
        else if (tab == 2 && r.skipped) rows.emplace_back(r.word, "");
        else if (tab == 3 && r.passed) rows.emplace_back(r.word, std::to_string(r.gold));
        else if (tab == 4 && r.passed) rows.emplace_back(r.word, std::to_string(r.exp));
    }
    return rows;
}

void MiniGameManager::closeResultAndContinue() {
    if (isSchoolVenue(m_venue) && m_reviewMode) {
        if (!m_reviewReport.stages[static_cast<size_t>(m_reviewStageIdx)].empty()) {
            m_stage = MiniGameStage::ReviewSelectLesson;
            return;
        }
        if (m_reviewReport.totalCount() > 0) {
            m_stage = MiniGameStage::ReviewSelectPnum;
            return;
        }
        m_reviewMode = false;
        m_stage = MiniGameStage::SelectGrade;
        return;
    }
    if (m_host.onExit) m_host.onExit();
}

bool MiniGameManager::hitTestHonorItem(int lx, int ly, int& outIsCup, int& outIdx) {
    if (lx < 88 || lx >= 316 || ly < 1 || ly >= 214) return false;
    int shelf = (ly * 3 - 3) / 213; // Matches HornorRoomWnd::mouseReleaseEvent:308
    if (shelf == 1) {
        int cupTotal = std::clamp(m_host.honorCups, 0, 10);
        if (cupTotal <= 0) return false;
        int cupStart = std::min(m_honorPage, std::max(0, cupTotal - 3));
        int cupShown = std::min(3, cupTotal - cupStart);
        if (cupShown <= 0) return false;
        int colW = 228 / cupShown;
        int col = ((lx - 88) * cupShown) / 228;
        if (col >= 0 && col < cupShown) {
            int cw = 40, ch = 70;
            nsrTex(kCupPixIds[cupStart + col], &cw, &ch);
            int ix = 88 + col * colW + (colW - cw) / 2;
            int iy = 72 + (71 - ch) / 2;
            if (hitRect(lx, ly, ix, iy, cw, ch)) {
                outIsCup = 1;
                outIdx = cupStart + col;
                return true;
            }
        }
    } else if (shelf == 2) {
        int medalTotal = std::clamp(m_host.honorMedals, 0, 27);
        if (medalTotal <= 0) return false;
        int medalStart = std::min(m_honorPage, std::max(0, medalTotal - 3));
        int medalShown = std::min(3, medalTotal - medalStart);
        if (medalShown <= 0) return false;
        int colW = 228 / medalShown;
        int col = ((lx - 88) * medalShown) / 228;
        if (col >= 0 && col < medalShown) {
            int mw = 45, mh = 45;
            nsrTex(kMedalPixIds[medalStart + col], &mw, &mh);
            int ix = 88 + col * colW + (colW - mw) / 2;
            int iy = 143 + (71 - mh) / 2;
            if (hitRect(lx, ly, ix, iy, mw, mh)) {
                outIsCup = 0;
                outIdx = medalStart + col;
                return true;
            }
        }
    }
    return false;
}

bool MiniGameManager::startSelectedLessonForTest() {
    if (!m_active || m_venue == VenueKind::HornorRoom) return (m_venue == VenueKind::HornorRoom);
    if (m_stage == MiniGameStage::SelectGrade) {
        m_stage = MiniGameStage::SelectLesson;
    }
    if (m_stage == MiniGameStage::SelectLesson) {
        beginPlaying();
    }
    if (m_venue == VenueKind::MusicGame) {
        if (m_schoolSub == SchoolSubMode::Piano) {
            if (!m_readyStarted) startPianoRound();
        } else {
            if (!m_readyStarted) startDrumRound();
        }
    } else {
        m_readyStarted = true;
        if (m_venue == VenueKind::SportsGame) {
            if (m_schoolSub == SchoolSubMode::Basket && m_basketState == 20) m_basketState = 0;
            else if (m_schoolSub == SchoolSubMode::Baseball && m_baseState == 0) m_baseState = 1;
        }
    }
    return m_stage == MiniGameStage::Playing;
}

bool MiniGameManager::submitTestAnswer() {
    if (!m_active || m_stage != MiniGameStage::Playing || m_venue == VenueKind::HornorRoom) return false;
    if (m_venue == VenueKind::MusicGame) {
        if (!m_readyStarted) {
            if (m_schoolSub == SchoolSubMode::Piano) startPianoRound();
            else startDrumRound();
        }
    } else {
        m_readyStarted = true;
        if (m_venue == VenueKind::SportsGame) {
            if (m_schoolSub == SchoolSubMode::Basket && m_basketState == 20) m_basketState = 0;
            else if (m_schoolSub == SchoolSubMode::Baseball && m_baseState == 0) m_baseState = 1;
        }
    }
    if (m_inExciseResult) {
        advanceFromExcise(2);
    }
    if (m_stage != MiniGameStage::Playing) return true;

    // Directly evaluate using the current venue logic
    if (m_venue == VenueKind::ShotGame) {
        if (m_shotState == 0) {
            m_shotState = 1;
            m_shotTick = 0;
            m_shotTickAccum = 0.0;
            m_shotStartX = 44;
            m_shotPetX = 44;
            m_shotActorSprite = 0xB1;
        }
        handleShotChoice(m_correctOptIdx);
    } else if (m_venue == VenueKind::SwimGame) {
        while (m_swimState == 1 && m_typedText.size() < m_swimTargetWord.size()) {
            handleSwimChar(m_swimTargetWord[m_typedText.size()]);
        }
    } else if (m_venue == VenueKind::BalanceGame) {
        if (m_balanceState == 0) {
            m_balanceHandVisible = 0;
            m_balanceState = 1;
        }
        m_balanceWaitingNext = false;
        m_balancePostDelay = 0.0;
        m_balanceTick = 1;
        m_balanceTickAccum = 0.0;
        m_balanceHitPlayed = false;
        m_balanceTiles = m_balanceTargetWord;
        m_balanceState = 2;
        m_balanceWordMode = 2;
        checkBalanceWord();
    } else if (m_venue == VenueKind::MusicGame) {
        if (m_host.onStopGameSound) m_host.onStopGameSound();
        m_musicReplayMode = 0;
        m_drumRolling = false;
        finishWordRound(true, false, false);
    } else {
        finishWordRound(true, false, false);
    }
    return true;
}

void MiniGameManager::handleKeyDown(SDL_Keycode key) {
    if (!m_active) return;

    if (m_helpPopup.handleKeyDown(key)) {
        return;
    }

    if (m_stage == MiniGameStage::ReviewSelectPnum) {
        if (key == SDLK_ESCAPE) {
            if (m_host.onExit) m_host.onExit();
        }
        return;
    }

    if (m_stage == MiniGameStage::ReviewSelectLesson) {
        int n = static_cast<int>(m_reviewReport.stages[static_cast<size_t>(m_reviewStageIdx)].size());
        if (key == SDLK_UP || key == SDLK_w) {
            if (m_reviewLessonIdx > 0) --m_reviewLessonIdx;
            if (m_reviewLessonIdx < m_reviewLessonScroll) m_reviewLessonScroll = m_reviewLessonIdx;
        } else if (key == SDLK_DOWN || key == SDLK_s) {
            if (m_reviewLessonIdx + 1 < n) ++m_reviewLessonIdx;
            if (m_reviewLessonIdx >= m_reviewLessonScroll + 4) m_reviewLessonScroll = m_reviewLessonIdx - 3;
        } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
            handleReviewSelectLessonClick(250, 215);
        } else if (key == SDLK_ESCAPE) {
            m_stage = MiniGameStage::ReviewSelectPnum;
        }
        return;
    }

    if (m_stage == MiniGameStage::EditWords) {
        const CwjlLesson* lesson = currentLesson();
        int n = lesson ? static_cast<int>(lesson->wordCount) : 0;
        if (key == SDLK_UP || key == SDLK_w) {
            if (m_editWordIdx > 0) --m_editWordIdx;
            if (m_editWordIdx < m_editWordScroll) m_editWordScroll = m_editWordIdx;
        } else if (key == SDLK_DOWN || key == SDLK_s) {
            if (m_editWordIdx + 1 < n) ++m_editWordIdx;
            if (m_editWordIdx >= m_editWordScroll + 6) m_editWordScroll = m_editWordIdx - 5;
        } else if (key == SDLK_SPACE) {
            if (m_editWordIdx >= 0 && m_editWordIdx < static_cast<int>(m_editWordSkipped.size())) {
                m_editWordSkipped[static_cast<size_t>(m_editWordIdx)] =
                    !m_editWordSkipped[static_cast<size_t>(m_editWordIdx)];
            }
        } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            handleEditWordsClick(260, 215);
        } else if (key == SDLK_ESCAPE) {
            m_editWordSkipped.clear();
            m_stage = MiniGameStage::SelectLesson;
        }
        return;
    }

    if (m_stage == MiniGameStage::SelectGrade) {
        if (!m_host.dict) return;
        int n = static_cast<int>(m_host.dict->grades().size());
        if (key == SDLK_UP || key == SDLK_w) {
            if (m_gradeIdx > 0) --m_gradeIdx;
            if (m_gradeIdx < m_gradeScroll) m_gradeScroll = m_gradeIdx;
        } else if (key == SDLK_DOWN || key == SDLK_s) {
            if (m_gradeIdx + 1 < n) ++m_gradeIdx;
            if (m_gradeIdx >= m_gradeScroll + 4) m_gradeScroll = m_gradeIdx - 3;
        } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
            m_lessonIdx = 0;
            m_lessonScroll = 0;
            m_stage = MiniGameStage::SelectLesson;
        } else if (key == SDLK_ESCAPE) {
            if (m_host.onExit) m_host.onExit();
        }
        return;
    }

    if (m_stage == MiniGameStage::SelectLesson) {
        if (isArenaVenue(m_venue)) {
            int n = static_cast<int>(m_flatLessons.size());
            if (key == SDLK_UP || key == SDLK_w) {
                if (m_flatIdx > 0) --m_flatIdx;
                if (m_flatIdx < m_flatScroll) m_flatScroll = m_flatIdx;
            } else if (key == SDLK_DOWN || key == SDLK_s) {
                if (m_flatIdx + 1 < n) ++m_flatIdx;
                if (m_flatIdx >= m_flatScroll + 4) m_flatScroll = m_flatIdx - 3;
            } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
                if (m_flatIdx >= 0 && m_flatIdx < n) {
                    m_gradeIdx = m_flatLessons[static_cast<size_t>(m_flatIdx)].gradeIdx;
                    m_lessonIdx = m_flatLessons[static_cast<size_t>(m_flatIdx)].lessonIdx;
                    beginPlaying();
                }
            } else if (key == SDLK_ESCAPE) {
                if (m_host.onExit) m_host.onExit();
            }
        } else if (m_host.dict) {
            const auto& g = m_host.dict->grades()[static_cast<size_t>(m_gradeIdx)];
            int n = static_cast<int>(g.lessons.size());
            if (key == SDLK_UP || key == SDLK_w) {
                if (m_lessonIdx > 0) --m_lessonIdx;
                if (m_lessonIdx < m_lessonScroll) m_lessonScroll = m_lessonIdx;
            } else if (key == SDLK_DOWN || key == SDLK_s) {
                if (m_lessonIdx + 1 < n) ++m_lessonIdx;
                if (m_lessonIdx >= m_lessonScroll + 4) m_lessonScroll = m_lessonIdx - 3;
            } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
                m_reviewMode = false;
                m_skipWords.clear();
                m_pendingReviewWordIds.clear();
                m_editWordSkipped.clear();
                beginPlaying();
            } else if (key == SDLK_ESCAPE) {
                m_stage = MiniGameStage::SelectGrade;
            }
        }
        return;
    }

    if (m_stage == MiniGameStage::Result) {
        if (isSchoolVenue(m_venue)) {
            if (key == SDLK_UP || key == SDLK_w) {
                m_resultTab = (m_resultTab + 4) % 5;
                m_resultScroll = 0;
                return;
            }
            if (key == SDLK_DOWN || key == SDLK_s) {
                m_resultTab = (m_resultTab + 1) % 5;
                m_resultScroll = 0;
                return;
            }
        }
        if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE || key == SDLK_ESCAPE) {
            closeResultAndContinue();
        }
        return;
    }

    if (m_venue == VenueKind::HornorRoom) {
        if (key == SDLK_LEFT || key == SDLK_a) {
            if (m_honorDetailIsCup >= 0) m_honorDetailIsCup = -1;
            else if (m_honorPage > 0) --m_honorPage;
        } else if (key == SDLK_RIGHT || key == SDLK_d) {
            if (m_honorDetailIsCup >= 0) m_honorDetailIsCup = -1;
            else {
                int maxItems = std::max(std::min(10, m_host.honorCups), std::min(27, m_host.honorMedals));
                int maxPage = std::max(0, maxItems - 3);
                if (m_honorPage < maxPage) ++m_honorPage;
            }
        } else if (key == SDLK_ESCAPE || key == SDLK_RETURN) {
            if (m_honorDetailIsCup >= 0) m_honorDetailIsCup = -1;
            else if (m_host.onExit) m_host.onExit();
        }
        return;
    }

    if (m_inExciseResult) {
        if (m_exciseShowCard) {
            if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE || key == SDLK_ESCAPE) {
                closeWordCardFromExcise();
            }
            return;
        }
        if (key == SDLK_RETURN || key == SDLK_SPACE || key == SDLK_n) advanceFromExcise(2);
        else if (key == SDLK_r && !m_lastAnswerCorrect) advanceFromExcise(0);
        else if (key == SDLK_ESCAPE) advanceFromExcise(2);
        return;
    }

    if (key == SDLK_ESCAPE) {
        commitPendingPianoReplayIfAny();
        finishGameSession();
        return;
    }

    if (!m_readyStarted && (key == SDLK_SPACE || key == SDLK_RETURN || key == SDLK_KP_ENTER)) {
        if (m_venue == VenueKind::MusicGame) {
            if (m_schoolSub == SchoolSubMode::Piano) startPianoRound();
            else startDrumRound();
        } else {
            m_readyStarted = true;
            if (m_venue == VenueKind::SportsGame) {
                if (m_schoolSub == SchoolSubMode::Basket && m_basketState == 20) m_basketState = 0;
                else if (m_schoolSub == SchoolSubMode::Baseball && m_baseState == 0) m_baseState = 1;
            }
        }
        return;
    }

    if (m_inFeedback) return;

    if (m_venue == VenueKind::ShotGame) {
        if (m_shotState == 1) {
            if (key == SDLK_1 || key == SDLK_KP_1) handleShotChoice(0);
            else if (key == SDLK_2 || key == SDLK_KP_2) handleShotChoice(1);
            else if (key == SDLK_3 || key == SDLK_KP_3) handleShotChoice(2);
        }
        return;
    }

    if (m_venue == VenueKind::SwimGame) {
        if (key == SDLK_BACKSPACE) {
            handleSwimBackspace();
        } else if (key >= SDLK_a && key <= SDLK_z && m_swimState == 1) {
            char lower = static_cast<char>('a' + (key - SDLK_a));
            char picked = '\0';
            for (int i = 0; i < m_swimBtnCount; ++i) {
                char c = m_swimButtons[static_cast<size_t>(m_swimBtnOffset + i)];
                if (std::tolower(static_cast<unsigned char>(c)) == static_cast<unsigned char>(lower)) {
                    picked = c;
                    if (m_typedText.size() < m_swimTargetWord.size() &&
                        c == m_swimTargetWord[m_typedText.size()]) {
                        break;
                    }
                }
            }
            if (picked != '\0') handleSwimChar(picked);
        }
        return;
    }

    if (m_venue == VenueKind::BalanceGame) {
        if (key >= SDLK_1 && key <= SDLK_9) {
            handleBalanceEraseTile(static_cast<int>(key - SDLK_1));
        }
        return;
    }

    if (m_venue == VenueKind::MusicGame) {
        if (m_schoolSub == SchoolSubMode::Piano) {
            if (m_musicReplayMode != 0) return;
            if (key >= SDLK_a && key <= SDLK_z) {
                char lower = static_cast<char>('a' + (key - SDLK_a));
                for (int i = 0; i < 8; ++i) {
                    char kc = m_musicKeys[static_cast<size_t>(i)];
                    if (kc != '\0' &&
                        std::tolower(static_cast<unsigned char>(kc)) == static_cast<unsigned char>(lower)) {
                        handleMusicKey(i);
                        return;
                    }
                }
            } else if (key >= SDLK_1 && key <= SDLK_8) {
                handleMusicKey(static_cast<int>(key - SDLK_1));
            }
        } else {
            if (key == SDLK_SPACE || key == SDLK_RETURN || key == SDLK_KP_ENTER) {
                handleDrumStrike();
                if (m_drumRolling && isDrumChainFinished()) {
                    finishDrumPlay();
                }
            }
        }
        return;
    }
}

void MiniGameManager::handleMouseMove(int lx, int ly) {
    m_mouseX = lx;
    m_mouseY = ly;

    if (m_helpPopup.handleMouseMove(lx, ly)) return;

    if (m_scrollDragging && (m_stage == MiniGameStage::SelectGrade || m_stage == MiniGameStage::SelectLesson ||
                             m_stage == MiniGameStage::ReviewSelectLesson || m_stage == MiniGameStage::EditWords ||
                             m_stage == MiniGameStage::Result)) {
        if (m_stage == MiniGameStage::SelectLesson && isArenaVenue(m_venue)) {
            int maxS = std::max(0, static_cast<int>(m_flatLessons.size()) - 4);
            int span = std::max(1, 208 - 141 - 24);
            int rel = std::clamp(ly - m_scrollDragGrabY - 141, 0, span);
            m_flatScroll = (maxS > 0) ? (rel * maxS + span / 2) / span : 0;
        } else if (m_stage == MiniGameStage::SelectGrade && m_host.dict) {
            int maxS = std::max(0, static_cast<int>(m_host.dict->grades().size()) - 4);
            int span = std::max(1, 178 - 106 - 24);
            int rel = std::clamp(ly - m_scrollDragGrabY - 106, 0, span);
            m_gradeScroll = (maxS > 0) ? (rel * maxS + span / 2) / span : 0;
        } else if (m_stage == MiniGameStage::SelectLesson && m_host.dict) {
            const auto& g = m_host.dict->grades()[static_cast<size_t>(m_gradeIdx)];
            int maxS = std::max(0, static_cast<int>(g.lessons.size()) - 4);
            int span = std::max(1, 178 - 106 - 24);
            int rel = std::clamp(ly - m_scrollDragGrabY - 106, 0, span);
            m_lessonScroll = (maxS > 0) ? (rel * maxS + span / 2) / span : 0;
        } else if (m_stage == MiniGameStage::ReviewSelectLesson) {
            int n = static_cast<int>(m_reviewReport.stages[static_cast<size_t>(m_reviewStageIdx)].size());
            int maxS = std::max(0, n - 4);
            int span = std::max(1, 178 - 106 - 24);
            int rel = std::clamp(ly - m_scrollDragGrabY - 106, 0, span);
            m_reviewLessonScroll = (maxS > 0) ? (rel * maxS + span / 2) / span : 0;
        } else if (m_stage == MiniGameStage::EditWords) {
            const CwjlLesson* lesson = currentLesson();
            int n = lesson ? static_cast<int>(lesson->wordCount) : 0;
            int maxS = std::max(0, n - 6);
            int span = std::max(1, 180 - 60 - 24);
            int rel = std::clamp(ly - m_scrollDragGrabY - 60, 0, span);
            m_editWordScroll = (maxS > 0) ? (rel * maxS + span / 2) / span : 0;
        } else if (m_stage == MiniGameStage::Result && isSchoolVenue(m_venue)) {
            int wCnt = 0, pCnt = 0, sCnt = 0;
            auto rows = buildSchoolResultRows(m_resultTab, wCnt, pCnt, sCnt);
            int maxS = std::max(0, static_cast<int>(rows.size()) - 8);
            int span = std::max(1, 209 - 73 - 24);
            int rel = std::clamp(ly - m_scrollDragGrabY - 73, 0, span);
            m_resultScroll = (maxS > 0) ? (rel * maxS + span / 2) / span : 0;
        }
        return;
    }

    if (m_stage == MiniGameStage::Playing && m_readyStarted && !m_inExciseResult && !m_inFeedback) {
        if (m_venue == VenueKind::BalanceGame && m_balanceEraserMode == 1) {
            m_balanceEraserX = lx - 10;
            m_balanceEraserY = ly - 10;
            if (!m_balanceTiles.empty()) {
                int totalW = getBalanceTotalWidth();
                int w0 = 0, h0 = 0;
                getBalanceTileSize(m_balanceTiles[0], w0, h0);
                if (lx >= 28 && lx <= 28 + totalW && ly >= 178 && ly <= 178 + h0) {
                    if (m_balanceSelectedIdx == -1 && m_balanceState == 1) {
                        m_balanceSelectedIdx = getBalanceTileAt(lx, ly);
                        m_balanceEraseRects.clear();
                    }
                    if (m_balanceSelectedIdx >= 0 &&
                        m_balanceSelectedIdx < static_cast<int>(m_balanceTiles.size())) {
                        int tileX = getBalanceTileX(m_balanceSelectedIdx);
                        int tw = 0, th = 0;
                        getBalanceTileSize(m_balanceTiles[static_cast<size_t>(m_balanceSelectedIdx)], tw, th);
                        if (lx >= tileX && lx <= tileX + tw && ly >= 178 && ly <= 178 + th) {
                            int ew = (tileX + tw) - lx;
                            int eh = (178 + th) - ly;
                            if (ew > 0 && eh > 0 && m_balanceEraseRects.size() < 128) {
                                m_balanceEraseRects.push_back(SDL_Rect{lx, ly, ew, eh});
                            }
                        }
                    }
                }
            }
        } else if (m_venue == VenueKind::CultureGame && m_schoolSub == SchoolSubMode::Line && m_lineDragging) {
            int moveDx = lx - m_linePrevX;
            int moveDy = ly - m_linePrevY;
            if (moveDx * moveDx + moveDy * moveDy >= 4) {
                m_lineMoved = true;
            }
            // 1:1 with game_line_view::mouseMoveEvent (game_line_view.c:678-886):
            // 4px blue continuous stroke; interpolate along fast drags so cells are never skipped
            auto appendCellIfNew = [&](int ci) {
                if (ci >= 0 && ci != m_lineLastCell) {
                    m_lineLastCell = ci;
                    m_typedText.push_back(m_lineCells[static_cast<size_t>(ci)].ch);
                    if (static_cast<size_t>(ci) < m_lineVisited.size()) {
                        m_lineVisited[static_cast<size_t>(ci)] = true;
                    }
                }
            };
            int cellW = 120 / std::max(1, m_lineGridN);
            int margin = std::min(5, cellW / 6);
            int steps = std::max(1, std::max(std::abs(moveDx), std::abs(moveDy)) / 4);
            for (int s = 1; s <= steps; ++s) {
                int sx = m_linePrevX + (moveDx * s) / steps;
                int sy = m_linePrevY + (moveDy * s) / steps;
                if (sx > 148 && sx < 268 && sy > 65 && sy < 185) {
                    appendCellIfNew(getLineCellAt(sx, sy, margin));
                }
            }
            if (lx > 148 && lx < 268 && ly > 65 && ly < 185) {
                if (m_lineSegments.size() < 2048) {
                    m_lineSegments.push_back(LineSeg{m_linePrevX, m_linePrevY, lx, ly});
                }
            } else if (ly > 65 && ly < 185) {
                int bx = (lx <= 148) ? 148 : 268;
                int pyClamped = std::clamp(m_linePrevY, 65, 185);
                if (m_lineSegments.size() < 2048) {
                    m_lineSegments.push_back(LineSeg{bx, pyClamped, bx, ly});
                }
                int col = (lx <= 148) ? 0 : (m_lineGridN - 1);
                int cellH = 120 / std::max(1, m_lineGridN);
                int row = std::clamp((ly - 65) / std::max(1, cellH), 0, m_lineGridN - 1);
                appendCellIfNew(row * m_lineGridN + col);
            } else if (lx > 148 && lx < 268) {
                int by = (ly <= 65) ? 65 : 185;
                int pxClamped = std::clamp(m_linePrevX, 148, 268);
                if (m_lineSegments.size() < 2048) {
                    m_lineSegments.push_back(LineSeg{pxClamped, by, lx, by});
                }
                int row = (ly <= 65) ? 0 : (m_lineGridN - 1);
                int col = std::clamp((lx - 148) / std::max(1, cellW), 0, m_lineGridN - 1);
                appendCellIfNew(row * m_lineGridN + col);
            }
            m_linePrevX = lx;
            m_linePrevY = ly;
        } else if (m_venue == VenueKind::CultureGame && m_schoolSub == SchoolSubMode::Eraser &&
                   m_eraserDragging) {
            if (ly > 153 && ly < 203) {
                m_eraserMoved = true;
                int dx = lx - m_eraserPressX;
                int dy = ly - m_eraserPressY;
                m_eraserMaxDistSq = std::max(m_eraserMaxDistSq, dx * dx + dy * dy);
                m_eraserPosX = lx - 10;
                m_eraserPosY = ly - 10;
                if (m_eraserSelectedIdx >= 0 &&
                    m_eraserSelectedIdx < static_cast<int>(m_eraserTiles.size())) {
                    int tx = getEraserTileX(m_eraserSelectedIdx);
                    int tw = 18, th = 34;
                    getEraserTileSize(m_eraserTiles[static_cast<size_t>(m_eraserSelectedIdx)], tw, th);
                    if (lx >= tx && lx < tx + tw) {
                        int sw = (tx + tw) - lx;
                        int sh = 201 - ly;
                        if (sw > 0 && sh > 0 && m_eraserSmearRects.size() < 256) {
                            m_eraserSmearRects.push_back(SDL_Rect{lx, ly, sw, sh});
                        }
                    }
                }
            }
        } else if (m_venue == VenueKind::SportsGame && m_schoolSub == SchoolSubMode::Baseball &&
                   m_baseState == 1) {
            if ((m_baseAiming || ly >= 111) && ly < 210) {
                m_baseAimLane = baseAimLaneForTest(lx, ly);
            } else {
                m_baseAimLane = -1;
            }
        }
    }
}

void MiniGameManager::handleMouseDown(int lx, int ly) {
    m_mouseX = lx;
    m_mouseY = ly;

    if (m_helpPopup.handleMouseDown(lx, ly)) return;

    if (m_stage == MiniGameStage::ReviewSelectPnum) {
        static constexpr SDL_Rect kStageRects[4] = {
            {129, 12, 52, 52}, {109, 123, 52, 52}, {236, 133, 52, 52}, {254, 24, 52, 52}
        };
        for (int s = 0; s < 4; ++s) {
            if (hitRect(lx, ly, kStageRects[s].x, kStageRects[s].y, kStageRects[s].w, kStageRects[s].h)) {
                m_reviewPressedStage = s;
                m_reviewAnimIdx = s * 4;
                return;
            }
        }
        return;
    }

    // Check scrollbar thumb / track grabs
    if (m_stage == MiniGameStage::SelectLesson && isArenaVenue(m_venue)) {
        if (hitRect(lx, ly, 288, 141, 20, 67)) {
            int maxS = std::max(0, static_cast<int>(m_flatLessons.size()) - 4);
            int thumbY = 141 + ((maxS > 0) ? (m_flatScroll * (67 - 24)) / maxS : 0);
            m_scrollDragging = true;
            m_scrollDragGrabY = (ly >= thumbY && ly < thumbY + 24) ? (ly - thumbY) : 12;
            handleMouseMove(lx, ly);
            return;
        }
    } else if ((m_stage == MiniGameStage::SelectGrade || m_stage == MiniGameStage::SelectLesson ||
                m_stage == MiniGameStage::ReviewSelectLesson) &&
               isSchoolVenue(m_venue)) {
        if (hitRect(lx, ly, 288, 106, 20, 72)) {
            int total = 0;
            int curS = 0;
            if (m_stage == MiniGameStage::SelectGrade) {
                total = m_host.dict ? static_cast<int>(m_host.dict->grades().size()) : 0;
                curS = m_gradeScroll;
            } else if (m_stage == MiniGameStage::SelectLesson) {
                total = m_host.dict ? static_cast<int>(m_host.dict->grades()[static_cast<size_t>(m_gradeIdx)].lessons.size()) : 0;
                curS = m_lessonScroll;
            } else {
                total = static_cast<int>(m_reviewReport.stages[static_cast<size_t>(m_reviewStageIdx)].size());
                curS = m_reviewLessonScroll;
            }
            int maxS = std::max(0, total - 4);
            int thumbY = 106 + ((maxS > 0) ? (curS * (72 - 24)) / maxS : 0);
            m_scrollDragging = true;
            m_scrollDragGrabY = (ly >= thumbY && ly < thumbY + 24) ? (ly - thumbY) : 12;
            handleMouseMove(lx, ly);
            return;
        }
    } else if (m_stage == MiniGameStage::EditWords && isSchoolVenue(m_venue)) {
        if (hitRect(lx, ly, 288, 60, 20, 120)) {
            const CwjlLesson* lesson = currentLesson();
            int total = lesson ? static_cast<int>(lesson->wordCount) : 0;
            int maxS = std::max(0, total - 6);
            int thumbY = 60 + ((maxS > 0) ? (m_editWordScroll * (120 - 24)) / maxS : 0);
            m_scrollDragging = true;
            m_scrollDragGrabY = (ly >= thumbY && ly < thumbY + 24) ? (ly - thumbY) : 12;
            handleMouseMove(lx, ly);
            return;
        }
    }

    if (m_stage == MiniGameStage::Playing && m_readyStarted && !m_inExciseResult && !m_inFeedback) {
        if (m_venue == VenueKind::BalanceGame && m_balanceState == 1) {
            if (lx > 18 && lx < 305 && ly > 174 && ly < 227) {
                m_balanceEraserMode = 1;
                m_balanceEraserX = lx - 10;
                m_balanceEraserY = ly - 10;
            }
            if (m_balanceSelectedIdx == -1) {
                m_balanceSelectedIdx = getBalanceTileAt(lx, ly);
                m_balanceEraseRects.clear();
            }
            return;
        }
        if (m_venue == VenueKind::MusicGame && m_schoolSub == SchoolSubMode::Piano &&
            m_musicReplayMode == 0) {
            int kw = 317, kh = 77;
            fileTex("icons/Musician/pianokey.png", &kw, &kh);
            int px = 2;
            int py = 240 - kh;
            int ky = py + 11;
            for (int i = 0; i < 8; ++i) {
                int keyW = 27, keyH = 64;
                fileTex("icons/Musician/key" + std::to_string(i + 1) + ".png", &keyW, &keyH);
                if (hitRect(lx, ly, px + kPianoKeyOffsets[i], ky, keyW, keyH)) {
                    m_musicMouseDown = true;
                    handleMusicKey(i);
                    return;
                }
            }
        }
        if (m_venue == VenueKind::MusicGame && m_schoolSub == SchoolSubMode::Drum &&
            m_readyStarted && m_drumRolling) {
            // DrumMainWnd::mousePressEvent (DrumMainWnd.c:449-468): drum area x=[107,212], y=[183,240]
            if (lx >= 107 && lx <= 212 && ly >= 183 && ly <= 240) {
                m_drumMouseDown = true;
                handleDrumStrike();
                return;
            }
        }
        if (m_venue == VenueKind::CultureGame && m_schoolSub == SchoolSubMode::Line && m_lineJudge == 0) {
            if (hitRect(lx, ly, 148, 65, 120, 120)) {
                m_lineDragging = true;
                m_lineMoved = false;
                m_lineSegments.clear();
                m_typedText.clear();
                std::fill(m_lineVisited.begin(), m_lineVisited.end(), false);
                m_lineLastCell = -1;
                m_linePrevX = lx;
                m_linePrevY = ly;
                int ci = getLineCellAt(lx, ly, 0);
                if (ci >= 0) {
                    m_lineLastCell = ci;
                    m_typedText.push_back(m_lineCells[static_cast<size_t>(ci)].ch);
                    if (static_cast<size_t>(ci) < m_lineVisited.size()) {
                        m_lineVisited[static_cast<size_t>(ci)] = true;
                    }
                }
                return;
            }
        }
        if (m_venue == VenueKind::CultureGame && m_schoolSub == SchoolSubMode::Eraser &&
            m_eraserJudgePhase == 0) {
            if (lx > 0 && lx < 320 && ly > 153 && ly < 203) {
                if (m_host.onPlayGameSound) {
                    m_host.onPlayGameSound("icons/sound/小游戏动作音效——橡皮擦.mp3");
                }
                m_eraserDragging = true;
                m_eraserMoved = false;
                m_eraserMaxDistSq = 0;
                m_eraserSelectedIdx = getEraserTileAt(lx, ly);
                m_eraserPressX = lx;
                m_eraserPressY = ly;
                m_eraserPosX = lx - 10;
                m_eraserPosY = ly - 10;
                m_eraserSmearRects.clear();
                return;
            }
        }
        if (m_venue == VenueKind::SportsGame && m_schoolSub == SchoolSubMode::Basket &&
            (m_basketState == 0 || m_basketState == 6 || m_basketState == 10)) {
            if (lx >= 120 && lx <= 163 && ly >= 200 && ly <= 240) {
                handleBasketShoot();
                return;
            }
        }
        if (m_venue == VenueKind::SportsGame && m_schoolSub == SchoolSubMode::Baseball &&
            m_baseState == 1) {
            m_baseAiming = (ly >= 111 && ly < 210);
            if (m_baseAiming) {
                m_baseAimLane = baseAimLaneForTest(lx, ly);
                return;
            }
        }
    }
}

void MiniGameManager::handleMouseUp(int lx, int ly) {
    m_mouseX = lx;
    m_mouseY = ly;
    if (m_scrollDragging) {
        m_lineDragging = false;
        m_eraserDragging = false;
        m_scrollDragging = false;
        return;
    }
    if (!m_active) {
        m_lineDragging = false;
        m_eraserDragging = false;
        return;
    }

    if (m_helpPopup.handleMouseUp(lx, ly)) {
        m_lineDragging = false;
        m_eraserDragging = false;
        return;
    }

    if (m_stage == MiniGameStage::Playing && m_venue == VenueKind::CultureGame &&
        m_schoolSub == SchoolSubMode::Line && m_lineDragging) {
        m_lineDragging = false;
        if (!m_lineMoved && m_lineTargetWord.size() > 1) {
            m_typedText.clear();
            m_lineSegments.clear();
            m_lineLastCell = -1;
            std::fill(m_lineVisited.begin(), m_lineVisited.end(), false);
            return;
        }
        if (!m_typedText.empty() && m_lineJudge == 0) {
            bool right = (m_typedText == m_lineTargetWord);
            m_lineJudge = right ? 2 : 4;
            m_lineResultRight = right;
            m_lineResultTimer = 1.0;
            if (m_host.onPlayGameSound) {
                m_host.onPlayGameSound(right ? "icons/sound/小游戏——文化课胜利音效.mp3"
                                             : "icons/sound/小游戏——文化课失败音效.mp3");
            }
        }
        return;
    }

    if (m_stage == MiniGameStage::Playing && m_venue == VenueKind::CultureGame &&
        m_schoolSub == SchoolSubMode::Eraser && m_eraserDragging) {
        m_eraserDragging = false;
        int dx = lx - m_eraserPressX;
        int dy = ly - m_eraserPressY;
        m_eraserMaxDistSq = std::max(m_eraserMaxDistSq, dx * dx + dy * dy);
        if (m_eraserSelectedIdx >= 0 &&
            m_eraserSelectedIdx < static_cast<int>(m_eraserTiles.size()) &&
            m_eraserMoved && m_eraserMaxDistSq > 25) {
            m_eraserTiles.erase(m_eraserTiles.begin() + m_eraserSelectedIdx);
            m_eraserSelectedIdx = -1;
            m_eraserSmearRects.clear();
            if (m_eraserTiles.size() <= m_eraserTargetWord.size()) {
                bool right = (m_eraserTiles == m_eraserTargetWord);
                m_eraserJudgeRight = right;
                m_eraserJudgePhase = 1;
                m_eraserJudgeTimer = 0.0;
                if (m_host.onPlayGameSound) {
                    m_host.onPlayGameSound(right ? "icons/sound/小游戏——文化课胜利音效.mp3"
                                                 : "icons/sound/小游戏——文化课失败音效.mp3");
                }
            }
        } else {
            m_eraserSelectedIdx = -1;
            m_eraserSmearRects.clear();
        }
        return;
    }

    if (m_stage == MiniGameStage::Playing && m_venue == VenueKind::SportsGame &&
        m_schoolSub == SchoolSubMode::Baseball && m_readyStarted &&
        !m_inExciseResult && !m_inFeedback && m_baseState == 1) {
        if (m_baseAiming) {
            m_baseAiming = false;
            if (ly < 210) {
                int lane = baseAimLaneForTest(lx, ly);
                if (lane >= 0 && lane <= 9) {
                    bool right = (lane <= static_cast<int>(m_baseDisplay.size())) &&
                                 (m_baseDisplay.substr(0, static_cast<size_t>(lane)) + m_baseCutChunk +
                                      m_baseDisplay.substr(static_cast<size_t>(lane)) == m_sportsWord);
                    m_baseFlightLane = lane;
                    m_baseShotRight = right;
                    m_baseState = 3;
                    m_baseBallX = 137;
                    m_baseBallY = 180;
                    m_baseTextX = 142;
                    m_baseTextY = 210;
                    m_baseTickAccum = 0.0;
                    return;
                }
            }
        }
    }

    if (m_stage == MiniGameStage::Playing && m_venue == VenueKind::BalanceGame) {
        int selIdx = m_balanceSelectedIdx;
        m_balanceSelectedIdx = -1;
        m_balanceEraseRects.clear();
        if (selIdx >= 0 && selIdx < static_cast<int>(m_balanceTiles.size())) {
            m_balanceTiles.erase(m_balanceTiles.begin() + selIdx);
            m_balanceEraserMode = 0;
            if (m_balanceState == 1 && m_balanceTiles.size() == m_balanceTargetWord.size()) {
                m_balanceState = 2;
                m_balanceEraserMode = 2;
                m_balanceEraserFlashTimer = 0.05;
                checkBalanceWord();
                m_balanceWordMode = 2;
            }
            return;
        }
        m_balanceEraserMode = 0;
    }

    if (m_stage == MiniGameStage::Playing && m_venue == VenueKind::MusicGame &&
        m_schoolSub == SchoolSubMode::Piano && m_musicMouseDown) {
        m_musicMouseDown = false;
        if (m_musicReplayMode == 0) {
            m_musicKeyFlash = -1;
            m_musicFlashTimer = 0.0;
        }
        return;
    }

    if (m_stage == MiniGameStage::Playing && m_venue == VenueKind::MusicGame &&
        m_schoolSub == SchoolSubMode::Drum && m_drumMouseDown) {
        m_drumMouseDown = false;
        m_drumJudge = 0;
        if (m_drumRolling && isDrumChainFinished()) {
            finishDrumPlay();
        }
        return;
    }

    if (m_stage == MiniGameStage::ReviewSelectPnum) handleReviewSelectPnumClick(lx, ly);
    else if (m_stage == MiniGameStage::ReviewSelectLesson) handleReviewSelectLessonClick(lx, ly);
    else if (m_stage == MiniGameStage::SelectGrade) handleSelectGradeClick(lx, ly);
    else if (m_stage == MiniGameStage::SelectLesson) handleSelectLessonClick(lx, ly);
    else if (m_stage == MiniGameStage::EditWords) handleEditWordsClick(lx, ly);
    else if (m_stage == MiniGameStage::Playing) handlePlayingClick(lx, ly);
    else handleResultClick(lx, ly);
}

void MiniGameManager::handleMouseWheel(int deltaY, int) {
    if (!m_active) return;
    if (m_helpPopup.handleMouseWheel(deltaY)) return;
    int step = (deltaY > 0) ? -1 : 1;
    if (m_stage == MiniGameStage::SelectGrade && m_host.dict) {
        int maxS = std::max(0, static_cast<int>(m_host.dict->grades().size()) - 4);
        m_gradeScroll = std::clamp(m_gradeScroll + step, 0, maxS);
    } else if (m_stage == MiniGameStage::SelectLesson) {
        if (isArenaVenue(m_venue)) {
            int maxS = std::max(0, static_cast<int>(m_flatLessons.size()) - 4);
            m_flatScroll = std::clamp(m_flatScroll + step, 0, maxS);
        } else if (m_host.dict) {
            const auto& g = m_host.dict->grades()[static_cast<size_t>(m_gradeIdx)];
            int maxS = std::max(0, static_cast<int>(g.lessons.size()) - 4);
            m_lessonScroll = std::clamp(m_lessonScroll + step, 0, maxS);
        }
    } else if (m_stage == MiniGameStage::ReviewSelectLesson) {
        int n = static_cast<int>(m_reviewReport.stages[static_cast<size_t>(m_reviewStageIdx)].size());
        int maxS = std::max(0, n - 4);
        m_reviewLessonScroll = std::clamp(m_reviewLessonScroll + step, 0, maxS);
    } else if (m_stage == MiniGameStage::EditWords) {
        const CwjlLesson* lesson = currentLesson();
        int n = lesson ? static_cast<int>(lesson->wordCount) : 0;
        int maxS = std::max(0, n - 6);
        m_editWordScroll = std::clamp(m_editWordScroll + step, 0, maxS);
    } else if (m_stage == MiniGameStage::Result && isSchoolVenue(m_venue)) {
        int wCnt = 0, pCnt = 0, sCnt = 0;
        auto rows = buildSchoolResultRows(m_resultTab, wCnt, pCnt, sCnt);
        int maxS = std::max(0, static_cast<int>(rows.size()) - 8);
        m_resultScroll = std::clamp(m_resultScroll + step, 0, maxS);
    }
}

void MiniGameManager::handleReviewSelectPnumClick(int lx, int ly) {
    m_reviewPressedStage = -1;
    if (hitRect(lx, ly, 11, 204, 56, 25)) {
        if (m_host.onExit) m_host.onExit();
        return;
    }
    if (hitRect(lx, ly, 253, 204, 56, 25)) {
        m_reviewMode = false;
        m_stage = MiniGameStage::SelectGrade;
        return;
    }
    static constexpr SDL_Rect kStageRects[4] = {
        {129, 12, 52, 52}, {109, 123, 52, 52}, {236, 133, 52, 52}, {254, 24, 52, 52}
    };
    for (int s = 0; s < 4; ++s) {
        if (hitRect(lx, ly, kStageRects[s].x, kStageRects[s].y, kStageRects[s].w, kStageRects[s].h)) {
            if (m_reviewReport.stageWordCount(s) > 0) {
                m_reviewStageIdx = s;
                m_reviewLessonIdx = 0;
                m_reviewLessonScroll = 0;
                m_stage = MiniGameStage::ReviewSelectLesson;
            }
            return;
        }
    }
}

void MiniGameManager::handleReviewSelectLessonClick(int lx, int ly) {
    if (hitRect(lx, ly, 31, 206, 56, 25)) {
        m_stage = MiniGameStage::ReviewSelectPnum;
        return;
    }
    if (hitRect(lx, ly, 291, 5, 23, 23)) {
        openHelpForCurrentStage();
        return;
    }
    // ChangeLib (265, 5, 23, 23) is disabled in ReviewSelectLessonWnd (ReviewSelectLessonWnd.c:408)
    auto& entries = m_reviewReport.stages[static_cast<size_t>(m_reviewStageIdx)];
    int n = static_cast<int>(entries.size());
    auto startSelectedReview = [&]() {
        if (n <= 0 || m_reviewLessonIdx < 0 || m_reviewLessonIdx >= n) return;
        LessonReviewEntry chosen = entries[static_cast<size_t>(m_reviewLessonIdx)];
        entries.erase(entries.begin() + m_reviewLessonIdx);
        int newN = static_cast<int>(entries.size());
        m_reviewLessonIdx = std::clamp(m_reviewLessonIdx, 0, std::max(0, newN - 1));
        m_reviewLessonScroll = std::clamp(m_reviewLessonScroll, 0, std::max(0, newN - 4));
        m_reviewMode = true;
        m_gradeIdx = chosen.gradeIdx;
        m_lessonIdx = chosen.lessonIdx;
        m_pendingReviewWordIds = std::move(chosen.dueWordIds);
        m_skipWords.clear();
        m_editWordSkipped.clear();
        beginPlaying();
    };
    if (hitRect(lx, ly, 233, 206, 56, 25)) {
        startSelectedReview();
        return;
    }
    int maxS = std::max(0, n - 4);
    if (hitRect(lx, ly, 288, 86, 20, 20)) {
        m_reviewLessonScroll = std::max(0, m_reviewLessonScroll - 1);
        return;
    }
    if (hitRect(lx, ly, 288, 178, 20, 20)) {
        m_reviewLessonScroll = std::min(maxS, m_reviewLessonScroll + 1);
        return;
    }
    for (int r = 0; r < 4; ++r) {
        int idx = m_reviewLessonScroll + r;
        if (idx >= n) break;
        if (hitRect(lx, ly, 11, 86 + r * 28, 276, 28)) {
            if (lx >= 245) {
                // Column 2 (edit icon) is disabled in Review mode
                return;
            }
            if (m_reviewLessonIdx == idx) {
                startSelectedReview();
            } else {
                m_reviewLessonIdx = idx;
            }
            return;
        }
    }
}

void MiniGameManager::handleEditWordsClick(int lx, int ly) {
    const CwjlLesson* lesson = currentLesson();
    if (!lesson) return;
    int n = static_cast<int>(lesson->wordCount);

    if (hitRect(lx, ly, 21, 206, 56, 25)) {
        m_editWordSkipped.clear();
        m_stage = MiniGameStage::SelectLesson;
        return;
    }
    if (hitRect(lx, ly, 95, 206, 56, 25)) {
        std::fill(m_editWordSkipped.begin(), m_editWordSkipped.end(), true);
        return;
    }
    if (hitRect(lx, ly, 169, 206, 56, 25)) {
        std::fill(m_editWordSkipped.begin(), m_editWordSkipped.end(), false);
        return;
    }
    if (hitRect(lx, ly, 243, 206, 56, 25)) {
        if (editSkippedCount() < n) {
            m_reviewMode = false;
            m_pendingReviewWordIds.clear();
            beginPlaying();
        }
        return;
    }
    int maxS = std::max(0, n - 6);
    if (hitRect(lx, ly, 288, 42, 20, 18)) {
        m_editWordScroll = std::max(0, m_editWordScroll - 1);
        return;
    }
    if (hitRect(lx, ly, 288, 180, 20, 18)) {
        m_editWordScroll = std::min(maxS, m_editWordScroll + 1);
        return;
    }
    for (int r = 0; r < 6; ++r) {
        int idx = m_editWordScroll + r;
        if (idx >= n) break;
        if (hitRect(lx, ly, 12, 42 + r * 25, 275, 25)) {
            m_editWordIdx = idx;
            if (idx < static_cast<int>(m_editWordSkipped.size())) {
                m_editWordSkipped[static_cast<size_t>(idx)] =
                    !m_editWordSkipped[static_cast<size_t>(idx)];
            }
            return;
        }
    }
}

void MiniGameManager::handleSelectGradeClick(int lx, int ly) {
    if (!m_host.dict) return;
    // StudySelectGradeWnd buttons:
    // Back (31, 206, 56, 25), Forward (233, 206, 56, 25), Help (291, 5, 23, 23), Lib (265, 5, 23, 23)
    if (hitRect(lx, ly, 31, 206, 56, 25)) {
        if (m_host.onExit) m_host.onExit();
        return;
    }
    if (hitRect(lx, ly, 265, 5, 23, 23)) {
        if (m_host.onOpenSelectLib) m_host.onOpenSelectLib();
        return;
    }
    if (hitRect(lx, ly, 291, 5, 23, 23)) {
        openHelpForCurrentStage();
        return;
    }
    if (hitRect(lx, ly, 233, 206, 56, 25)) {
        m_lessonIdx = 0;
        m_lessonScroll = 0;
        m_stage = MiniGameStage::SelectLesson;
        return;
    }
    // Scrollbar arrows (288, 86, 20, 20) & (288, 178, 20, 20)
    int n = static_cast<int>(m_host.dict->grades().size());
    int maxS = std::max(0, n - 4);
    if (hitRect(lx, ly, 288, 86, 20, 20)) {
        m_gradeScroll = std::max(0, m_gradeScroll - 1);
        return;
    }
    if (hitRect(lx, ly, 288, 178, 20, 20)) {
        m_gradeScroll = std::min(maxS, m_gradeScroll + 1);
        return;
    }
    // 4 visible grade rows inside (11, 84, 276, 114), lineHeight = 28
    for (int r = 0; r < 4; ++r) {
        int idx = m_gradeScroll + r;
        if (idx >= n) break;
        if (hitRect(lx, ly, 11, 86 + r * 28, 276, 28)) {
            if (m_gradeIdx == idx) {
                m_lessonIdx = 0;
                m_lessonScroll = 0;
                m_stage = MiniGameStage::SelectLesson;
            } else {
                m_gradeIdx = idx;
            }
            return;
        }
    }
}

void MiniGameManager::handleSelectLessonClick(int lx, int ly) {
    if (!m_host.dict) return;

    if (isArenaVenue(m_venue)) {
        // ContestSelectLessonWnd exact coordinates
        if (hitRect(lx, ly, 291, 4, 25, 25)) {
            if (m_host.onExit) m_host.onExit();
            return;
        }
        // Difficulty row y in [63, 78]
        if (ly >= 63 && ly <= 78) {
            if (lx >= 91 && lx <= 158) { m_difficulty = 0; return; }
            if (lx >= 166 && lx <= 233) { m_difficulty = 1; return; }
            if (lx >= 239 && lx <= 307) { m_difficulty = 2; return; }
        }
        // Submode row y in [88, 106]
        if (ly >= 88 && ly <= 106) {
            if (lx >= 91 && lx <= 185) { m_submode = 0; return; }
            if (lx >= 201 && lx <= 296) { m_submode = 1; return; }
        }
        int n = static_cast<int>(m_flatLessons.size());
        int maxS = std::max(0, n - 4);
        if (hitRect(lx, ly, 288, 121, 20, 20)) {
            m_flatScroll = std::max(0, m_flatScroll - 1);
            return;
        }
        if (hitRect(lx, ly, 288, 208, 20, 20)) {
            m_flatScroll = std::min(maxS, m_flatScroll + 1);
            return;
        }
        for (int r = 0; r < 4; ++r) {
            int idx = m_flatScroll + r;
            if (idx >= n) break;
            if (hitRect(lx, ly, 11, 122 + r * 26, 276, 26)) {
                m_flatIdx = idx;
                m_gradeIdx = m_flatLessons[static_cast<size_t>(idx)].gradeIdx;
                m_lessonIdx = m_flatLessons[static_cast<size_t>(idx)].lessonIdx;
                m_reviewMode = false;
                m_skipWords.clear();
                m_pendingReviewWordIds.clear();
                m_editWordSkipped.clear();
                beginPlaying();
                return;
            }
        }
        return;
    }

    // StudySelectLessonWnd exact coordinates
    if (hitRect(lx, ly, 31, 206, 56, 25)) {
        m_stage = MiniGameStage::SelectGrade;
        return;
    }
    if (hitRect(lx, ly, 265, 5, 23, 23)) {
        if (m_host.onOpenSelectLib) m_host.onOpenSelectLib();
        return;
    }
    if (hitRect(lx, ly, 291, 5, 23, 23)) {
        openHelpForCurrentStage();
        return;
    }
    if (hitRect(lx, ly, 233, 206, 56, 25)) {
        m_reviewMode = false;
        m_skipWords.clear();
        m_pendingReviewWordIds.clear();
        m_editWordSkipped.clear();
        beginPlaying();
        return;
    }
    const auto& g = m_host.dict->grades()[static_cast<size_t>(m_gradeIdx)];
    int n = static_cast<int>(g.lessons.size());
    int maxS = std::max(0, n - 4);
    if (hitRect(lx, ly, 288, 86, 20, 20)) {
        m_lessonScroll = std::max(0, m_lessonScroll - 1);
        return;
    }
    if (hitRect(lx, ly, 288, 178, 20, 20)) {
        m_lessonScroll = std::min(maxS, m_lessonScroll + 1);
        return;
    }
    for (int r = 0; r < 4; ++r) {
        int idx = m_lessonScroll + r;
        if (idx >= n) break;
        if (hitRect(lx, ly, 11, 86 + r * 28, 276, 28)) {
            if (lx >= 245) {
                m_lessonIdx = idx;
                openEditWordsStage();
                return;
            }
            if (m_lessonIdx == idx) {
                m_reviewMode = false;
                m_skipWords.clear();
                m_pendingReviewWordIds.clear();
                m_editWordSkipped.clear();
                beginPlaying();
            } else {
                m_lessonIdx = idx;
            }
            return;
        }
    }
}

void MiniGameManager::handleShotChoice(int optIdx) {
    if (m_shotState != 1 || optIdx < 0 || optIdx > 2) return;
    m_chosenOptIdx = optIdx;
    m_shotState = 2;
    m_shotTick = 0;
    m_shotTickAccum = 0.0;
    m_shotStartX = m_shotPetX;
    m_shotDistX = 292 - m_shotPetX;
    bool right = (optIdx == m_correctOptIdx);
    finishWordRound(right, false, false);
}

void MiniGameManager::handleSwimChar(char ch) {
    if (m_swimState != 1) return;
    if (m_typedText.size() >= m_swimTargetWord.size()) return;
    m_typedText.push_back(ch);
    refreshSwimDisplayExample(false);
    generateSwimButtons();

    if (m_typedText.size() >= m_swimTargetWord.size()) {
        m_swimState = 2;
        m_swimPoolScrollPx = m_swimScrollMax;
        m_swimTick = 0;
        m_swimTickAccum = 0.0;
        m_swimWon = (m_typedText == m_swimTargetWord);
        finishWordRound(m_swimWon, false, false);
    }
}

void MiniGameManager::handleSwimBackspace() {
    if (m_swimState != 1 || m_typedText.empty()) return;
    m_typedText.pop_back();
    refreshSwimDisplayExample(false);
    generateSwimButtons();
}

void MiniGameManager::handleBalanceEraseTile(int tileIdx) {
    if (m_balanceState != 1) return;
    if (tileIdx < 0 || tileIdx >= static_cast<int>(m_balanceTiles.size())) return;
    m_balanceTiles.erase(m_balanceTiles.begin() + tileIdx);
    m_balanceEraseRects.clear();
    m_balanceSelectedIdx = -1;
    m_balanceEraserMode = 0;
    if (m_balanceTiles.size() == m_balanceTargetWord.size()) {
        m_balanceState = 2;
        m_balanceEraserMode = 2;
        m_balanceEraserFlashTimer = 0.05;
        checkBalanceWord();
        m_balanceWordMode = 2;
    }
}

void MiniGameManager::handleMusicKey(int keyIdx) {
    if (!m_readyStarted || m_schoolSub != SchoolSubMode::Piano || m_musicReplayMode != 0 ||
        m_musicCursor < 0 || keyIdx < 0 || keyIdx >= 8) {
        return;
    }
    char ch = m_musicKeys[static_cast<size_t>(keyIdx)];
    if (!ch) return;
    m_musicKeyFlash = keyIdx;
    m_musicFlashTimer = 0.2;
    if (m_host.onPlayGameSound) {
        m_host.onPlayGameSound("icons/Musician/钢琴游戏单音—" + std::to_string(keyIdx + 1) + ".mp3");
    }
    if (m_musicCursor >= static_cast<int>(m_musicUpperChain.size()) ||
        m_musicCursor >= static_cast<int>(m_musicLowerChain.size())) {
        return;
    }

    m_musicPressedKeys.push_back(keyIdx);
    auto& upperItem = m_musicUpperChain[static_cast<size_t>(m_musicCursor)];
    auto& lowerItem = m_musicLowerChain[static_cast<size_t>(m_musicCursor)];
    if (ch == upperItem.ch) {
        upperItem.color = 2;
        lowerItem.ch = ch;
        lowerItem.color = 2;
    } else {
        upperItem.color = 3;
        lowerItem.ch = ch;
        lowerItem.color = 3;
        ++m_musicMistakes;
    }
    recalcMusicColorLayout(m_musicLowerChain, 26, 145, 270);

    m_musicCursor = findNextChainAlphaPos(m_musicUpperChain, m_musicCursor);
    updatePianoKeysForCursor();

    if (m_musicCursor == -1) {
        int redCnt = countChainColor2Alpha(m_musicUpperChain);
        int totalAlpha = countChainAlphaTotal(m_musicUpperChain);
        if (redCnt == totalAlpha && totalAlpha > 0) {
            // MusicianMainWnd::PlayBtnClick: play full song MP3, poll 200ms until idle
            m_musicReplayMode = 1;
            m_musicReplayAccum = 0.0;
            if (m_host.onPlayGameSound && !m_musicMp3RelPath.empty()) {
                m_host.onPlayGameSound(m_musicMp3RelPath);
            }
        } else {
            // MusicianMainWnd::StartManualPlay: replay pressed keys along .ti timeline at 10ms ticks
            if (!m_musicTimeInfo.empty() && !m_musicPressedKeys.empty()) {
                m_musicReplayMode = 2;
                m_musicReplayAccum = 0.0;
                m_musicManualTick = 0;
                m_musicManualIdx = 0;
            } else {
                m_musicReplayMode = 0;
                finishWordRound(false, false, true);
            }
        }
    }
}

void MiniGameManager::handleDrumStrike() {
    if (!m_readyStarted || m_schoolSub != SchoolSubMode::Drum || !m_drumRolling || isDrumRollEnd()) {
        return;
    }
    // 1:1 with QDrumRoll::ClickDrum (QDrumRoll.c:29-69) + DrumMainWnd::ClickDrum (382-408)
    int bestDiff = 0x0fffffff;
    char hitCh = '\0';
    for (int i = static_cast<int>(m_drumNotes.size()) - 1; i >= 0; --i) {
        int diff = (m_drumNotes[static_cast<size_t>(i)].timeMs - m_drumScrollMs) / 10;
        if (diff < 0) diff = -diff;
        if (bestDiff <= diff) break;
        bestDiff = diff;
        hitCh = m_drumNotes[static_cast<size_t>(i)].ch;
    }

    int judge = 4;
    if (bestDiff < 20) judge = 1;
    else if (bestDiff < 30) judge = 2;
    else if (bestDiff < 40) judge = 3;

    ColorCharItem* targetBlank = nullptr;
    for (auto& item : m_drumChain) {
        if (item.color == 6) {
            targetBlank = &item;
            break;
        }
    }

    if (judge < 4) {
        if (targetBlank && hitCh != '\0' && targetBlank->ch == hitCh) {
            targetBlank->color = 2;
        } else {
            if (targetBlank) {
                if (hitCh != '\0') targetBlank->ch = hitCh;
                targetBlank->color = 3;
            }
            judge = 4;
        }
    } else {
        if (targetBlank) {
            targetBlank->color = 3;
        }
    }

    m_drumJudge = judge;
    m_drumJudgeTimer = 0.25;
}

void MiniGameManager::handleBasketShoot() {
    if (!m_readyStarted || m_schoolSub != SchoolSubMode::Basket) return;
    if (m_basketState != 0 && m_basketState != 6 && m_basketState != 10) return;
    int choice = basketMoveStopPositionForTest(m_basketMoveY);
    m_basketShotRight = (choice == m_basketCorrectChoice);
    m_basketState = 1;
    m_basketBallX = 120;
    m_basketBallY = 200;
    m_basketBallRising = true;
    m_basketTickAccum = 0.0;
    if (m_host.onPlayGameSound) {
        m_host.onPlayGameSound(m_basketShotRight ? "icons/sound/小游戏动作音效——进篮.mp3"
                                                 : "icons/sound/小游戏动作音效——投出篮外.mp3");
    }
}

void MiniGameManager::handlePlayingClick(int lx, int ly) {
    if (m_venue == VenueKind::HornorRoom) {
        if (hitRect(lx, ly, 20, 206, 62, 26)) {
            m_honorDetailIsCup = -1;
            if (m_host.onExit) m_host.onExit();
            return;
        }
        int maxItems = std::max(std::clamp(m_host.honorCups, 0, 10), std::clamp(m_host.honorMedals, 0, 27));
        int maxPage = std::max(0, maxItems - 3);
        if (hitRect(lx, ly, 249, 212, 20, 20)) {
            m_honorDetailIsCup = -1;
            if (m_honorPage > 0) --m_honorPage;
            return;
        }
        if (hitRect(lx, ly, 280, 212, 20, 20)) {
            m_honorDetailIsCup = -1;
            if (m_honorPage < maxPage) ++m_honorPage;
            return;
        }
        if (m_honorDetailIsCup >= 0 && ly < 85) {
            m_honorDetailIsCup = -1;
            return;
        }
        int hitCup = -1, hitIdx = 0;
        if (hitTestHonorItem(lx, ly, hitCup, hitIdx)) {
            m_honorDetailIsCup = hitCup;
            m_honorDetailIdx = hitIdx;
            return;
        }
        if (m_honorDetailIsCup >= 0) {
            m_honorDetailIsCup = -1;
        }
        return;
    }

    // Per-word ExciseResultWnd popup
    if (m_inExciseResult) {
        if (m_exciseShowCard) {
            if (hitRect(lx, ly, 286, 10, 24, 24)) {
                closeWordCardFromExcise();
                return;
            }
            const CwjlWord* curCardWord =
                (m_qIndex < static_cast<int>(m_roundWords.size()))
                    ? &m_roundWords[static_cast<size_t>(m_qIndex)]
                    : nullptr;
            for (int t = 0; t < 7; ++t) {
                if (hitRect(lx, ly, 11 + t * 43, 212, 41, 22)) {
                    if (!curCardWord) return;
                    bool enabled = (t == 0) ||
                                   (t == 1 && !curCardWord->fanYiWords.empty()) ||
                                   (t == 2 && !curCardWord->jinYiWords.empty()) ||
                                   (t == 3 && !curCardWord->tongYinWords.empty()) ||
                                   (t == 4 && !curCardWord->xingJinWords.empty()) ||
                                   (t == 5 && curCardWord->hasExample) ||
                                   (t == 6 && curCardWord->hasPic);
                    if (enabled) {
                        m_wordCardTab = t;
                    }
                    return;
                }
            }
            if (hitRect(lx, ly, 12, 18, 22, 18)) {
                if (curCardWord && m_host.onPlayWordSound) {
                    m_host.onPlayWordSound(curCardWord->word);
                }
                return;
            }
            closeWordCardFromExcise();
            return;
        }
        int dx = (320 - 226) / 2; // 47
        int dy = (240 - 149) / 2; // 45
        if (!m_lastAnswerCorrect && hitRect(lx, ly, dx + 9, dy + 117, 68, 27)) {
            advanceFromExcise(0); // redo
            return;
        }
        if (hitRect(lx, ly, dx + 80, dy + 117, 68, 27)) {
            advanceFromExcise(1); // word card
            return;
        }
        if (hitRect(lx, ly, dx + 151, dy + 117, 68, 27)) {
            advanceFromExcise(2); // next
            return;
        }
        return;
    }

    if (m_inFeedback) return;

    if (m_venue == VenueKind::ShotGame) {
        // Baked buttons on 0xA0: Exit (295,4,23,23), Help (271,4,23,23), Sound (247,4,23,23), NextLine (222,7,17,17)
        if (hitRect(lx, ly, 295, 4, 23, 23)) { finishGameSession(); return; }
        if (hitRect(lx, ly, 271, 4, 23, 23)) {
            if (m_host.onStopWordSound) m_host.onStopWordSound();
            openHelpForCurrentStage();
            return;
        }
        if (hitRect(lx, ly, 247, 4, 23, 23) && m_shotCanSound) {
            if (m_host.onPlayWordSound && m_qIndex < static_cast<int>(m_roundWords.size())) {
                m_host.onPlayWordSound(m_roundWords[static_cast<size_t>(m_qIndex)].word);
            }
            return;
        }
        if (hitRect(lx, ly, 222, 7, 17, 17) && m_explLines.size() >= 2) {
            m_explPage = (m_explPage + 1) % static_cast<int>(m_explLines.size());
            return;
        }
        if (m_shotState == 1 && hitRect(lx, ly, 150, 40, 160, 120)) {
            handleShotChoice((ly - 40) / 40);
        }
        return;
    }

    if (m_venue == VenueKind::SwimGame) {
        if (hitRect(lx, ly, 292, 5, 21, 21)) { finishGameSession(); return; }
        if (hitRect(lx, ly, 266, 5, 21, 21)) {
            if (m_host.onStopWordSound) m_host.onStopWordSound();
            openHelpForCurrentStage();
            return;
        }
        if (hitRect(lx, ly, 240, 5, 21, 21) && m_swimCanSound) {
            if (m_host.onPlayWordSound && m_qIndex < static_cast<int>(m_roundWords.size())) {
                m_host.onPlayWordSound(m_roundWords[static_cast<size_t>(m_qIndex)].word);
            }
            return;
        }
        if (hitRect(lx, ly, 265, 141, 55, 50)) { handleSwimBackspace(); return; }
        if (m_swimState == 1) {
            for (int i = 0; i < 8; ++i) {
                char c = m_swimButtons[static_cast<size_t>(i)];
                if (c != '\0' && hitRect(lx, ly, i * 38 + 12, 194, 28, 40)) {
                    handleSwimChar(c);
                    return;
                }
            }
        }
        return;
    }

    if (m_venue == VenueKind::BalanceGame) {
        if (hitRect(lx, ly, 295, 5, 22, 23)) { finishGameSession(); return; }
        if (hitRect(lx, ly, 272, 5, 22, 23)) {
            if (m_host.onStopWordSound) m_host.onStopWordSound();
            openHelpForCurrentStage();
            return;
        }
        if (hitRect(lx, ly, 249, 5, 22, 23) && m_balanceCanSound) {
            if (m_host.onPlayWordSound && m_qIndex < static_cast<int>(m_roundWords.size())) {
                m_host.onPlayWordSound(m_roundWords[static_cast<size_t>(m_qIndex)].word);
            }
            return;
        }
        if (hitRect(lx, ly, 221, 29, 19, 19) && m_explLines.size() > 2) {
            int pages = (static_cast<int>(m_explLines.size()) + 1) / 2;
            m_explPage = (m_explPage + 1) % pages;
            return;
        }
        return;
    }

    // Common school header buttons (except Line has Exit/Next at bottom-left + PlaySound top-left)
    if (m_venue == VenueKind::CultureGame && m_schoolSub == SchoolSubMode::Line) {
        if (m_lineJudge != 0) return;
        if (hitRect(lx, ly, 15, 11, 20, 18)) {
            if (m_qIndex < static_cast<int>(m_roundWords.size()) && m_host.onPlayWordSound) {
                m_host.onPlayWordSound(m_roundWords[static_cast<size_t>(m_qIndex)].word);
            }
            return;
        }
        if (hitRect(lx, ly, 8, 207, 56, 25)) { finishGameSession(); return; }
        if (hitRect(lx, ly, 72, 207, 56, 25)) {
            finishWordRound(false, true, false);
            return;
        }
        if (!m_readyStarted && hitRect(lx, ly, 148, 65, 120, 120)) {
            m_readyStarted = true;
            return;
        }
        return;
    }

    // All other 5 School sub-games have Exit (255, 35, 58, 27), Next (255, 64, 58, 27), Up/Down (230, 35/68, 20, 20)
    if (m_venue == VenueKind::CultureGame && m_schoolSub == SchoolSubMode::Eraser && m_eraserJudgePhase > 0) {
        return;
    }
    if (hitRect(lx, ly, 14, 11, 22, 18)) {
        if (m_venue == VenueKind::MusicGame) {
            if (m_schoolSub == SchoolSubMode::Piano && !m_musicCanSound) return;
            if (m_schoolSub == SchoolSubMode::Drum &&
                (!m_drumCanSound || (m_drumRolling && m_host.isGameSoundIdle && !m_host.isGameSoundIdle()))) {
                return;
            }
        }
        if (m_qIndex < static_cast<int>(m_roundWords.size()) && m_host.onPlayWordSound) {
            m_host.onPlayWordSound(m_roundWords[static_cast<size_t>(m_qIndex)].word);
        }
        return;
    }
    if (hitRect(lx, ly, 255, 34, 59, 28)) {
        commitPendingPianoReplayIfAny();
        if (m_host.onStopGameSound) m_host.onStopGameSound();
        m_musicReplayMode = 0;
        m_drumRolling = false;
        finishGameSession();
        return;
    }
    if (hitRect(lx, ly, 255, 62, 59, 29)) {
        if (m_venue == VenueKind::MusicGame && m_schoolSub == SchoolSubMode::Piano && m_musicReplayMode != 0) {
            commitPendingPianoReplayIfAny();
            ++m_qIndex;
            setupRound();
            return;
        }
        if (m_host.onStopGameSound) m_host.onStopGameSound();
        m_musicReplayMode = 0;
        m_drumRolling = false;
        finishWordRound(false, true, false);
        return;
    }
    if (hitRect(lx, ly, 230, 35, 20, 20) && m_explPage > 0) {
        --m_explPage;
        return;
    }
    if (hitRect(lx, ly, 230, 68, 20, 20)) {
        int pages = std::max(1, (static_cast<int>(m_explLines.size()) + 1) / 2);
        if (m_explPage + 1 < pages) ++m_explPage;
        return;
    }

    if (!m_readyStarted) {
        bool hitReady = false;
        if (m_venue == VenueKind::SportsGame) {
            hitReady = hitRect(lx, ly, 85, 140, 120, 31);
        } else {
            int rw = 120, rh = 30;
            fileTex("icons/public/readygo.png", &rw, &rh);
            int ry = (m_venue == VenueKind::CultureGame && m_schoolSub == SchoolSubMode::Eraser) ? 155 : 150;
            hitReady = hitRect(lx, ly, (320 - rw) / 2, ry, rw, rh);
        }
        if (hitReady) {
            if (m_venue == VenueKind::MusicGame) {
                if (m_schoolSub == SchoolSubMode::Piano) startPianoRound();
                else startDrumRound();
            } else {
                m_readyStarted = true;
                if (m_venue == VenueKind::SportsGame) {
                    if (m_schoolSub == SchoolSubMode::Basket) {
                        m_basketState = 0;
                        m_basketMoveY = 227;
                    } else if (m_schoolSub == SchoolSubMode::Baseball) {
                        m_baseState = 1;
                    }
                }
            }
        }
        return;
    }

    if (m_venue == VenueKind::MusicGame) {
        return;
    }

    return;
}

void MiniGameManager::handleResultClick(int lx, int ly) {
    if (isArenaVenue(m_venue)) {
        if (hitRect(lx, ly, 283, 156, 25, 25)) {
            closeResultAndContinue();
        }
        return;
    }

    // WordQueueSchoolRecordWnd
    if (hitRect(lx, ly, 293, 5, 23, 23)) {
        closeResultAndContinue();
        return;
    }
    if (hitRect(lx, ly, 267, 5, 23, 23)) {
        openHelpForCurrentStage();
        return;
    }
    static constexpr int kTabYs[5] = {60, 93, 127, 160, 193};
    for (int t = 0; t < 5; ++t) {
        if (hitRect(lx, ly, 15, kTabYs[t], 94, 27)) {
            m_resultTab = t;
            m_resultScroll = 0;
            return;
        }
    }
    if (hitRect(lx, ly, 289, 52, 20, 21)) {
        m_resultScroll = std::max(0, m_resultScroll - 1);
        return;
    }
    if (hitRect(lx, ly, 289, 209, 20, 21)) {
        int wCnt = 0, pCnt = 0, sCnt = 0;
        auto rows = buildSchoolResultRows(m_resultTab, wCnt, pCnt, sCnt);
        int maxS = std::max(0, static_cast<int>(rows.size()) - 8);
        m_resultScroll = std::min(maxS, m_resultScroll + 1);
    }
}

void MiniGameManager::update(double dt) {
    if (!m_active) return;

    m_animAccum += dt;
    while (m_animAccum >= 0.16) {
        m_animAccum -= 0.16;
        ++m_animTick;
    }

    if (m_stage == MiniGameStage::ReviewSelectPnum && m_reviewPressedStage < 0 && !m_helpPopup.isOpen()) {
        m_reviewAnimAccum += dt;
        while (m_reviewAnimAccum >= 0.5) {
            m_reviewAnimAccum -= 0.5;
            m_reviewAnimIdx = (m_reviewAnimIdx + 1) % 17;
        }
        return;
    }

    if (m_musicFlashTimer > 0.0) {
        m_musicFlashTimer = std::max(0.0, m_musicFlashTimer - dt);
        if (m_musicFlashTimer <= 0.0) m_musicKeyFlash = -1;
    }
    if (m_drumJudgeTimer > 0.0) {
        m_drumJudgeTimer = std::max(0.0, m_drumJudgeTimer - dt);
        if (m_drumJudgeTimer <= 0.0 && !m_drumMouseDown) m_drumJudge = 0;
    }

    if (m_stage != MiniGameStage::Playing || m_helpPopup.isOpen() || m_inExciseResult) return;

    if (m_inFeedback) {
        m_feedbackTimer -= dt;
        if (m_feedbackTimer <= 0.0) {
            m_inFeedback = false;
            ++m_qIndex;
            setupRound();
        }
        return;
    }

    if (m_venue == VenueKind::ShotGame) {
        // 1:1 with ShotGameWnd::timertimeout (ShotGameWnd.c:723-783)
        m_shotTickAccum += dt;
        while (m_shotTickAccum + 1e-9 >= 0.1) {
            m_shotTickAccum = std::max(0.0, m_shotTickAccum - 0.1);
            ++m_shotTick;
            if (m_shotState == 0) {
                if (m_shotTick < m_shotState0Ticks) {
                    m_shotPetX = m_shotStartX + (m_shotTick * 48) / m_shotState0Ticks;
                } else {
                    m_shotState = 1;
                    m_shotStartX = m_shotPetX - 13;
                    m_shotPetX = m_shotStartX;
                    m_shotActorSprite = 0xB1;
                    m_shotTick = 0;
                }
            } else if (m_shotState == 1) {
                if (m_shotTick < m_shotState1Ticks) {
                    m_shotPetX = m_shotStartX + (m_shotTick * 180) / m_shotState1Ticks;
                } else {
                    m_shotState = 2;
                    m_shotTick = 0;
                    m_shotActorSprite = 0xB2;
                    m_shotStartX = m_shotPetX + 13;
                    m_shotPetX = m_shotStartX;
                    m_shotDistX = 292 - m_shotPetX;
                    m_chosenOptIdx = -1;
                    finishWordRound(false, false, false);
                }
            } else {
                if (m_shotTick < m_shotState2Ticks) {
                    m_shotPetX = m_shotStartX + (m_shotTick * m_shotDistX) / m_shotState2Ticks;
                } else {
                    ++m_qIndex;
                    setupRound();
                    break;
                }
            }
        }
    } else if (m_venue == VenueKind::SwimGame) {
        // 1:1 with SwimGameWnd::timertimeout (SwimGameWnd.c:555-606)
        m_swimTickAccum += dt;
        while (m_swimTickAccum + 1e-9 >= 0.1) {
            m_swimTickAccum = std::max(0.0, m_swimTickAccum - 0.1);
            ++m_swimTick;
            if (m_swimState == 1) {
                m_swimPoolScrollPx = (m_swimTick * m_swimScrollMax) / m_swimState1Ticks;
                if (m_swimPoolScrollPx > m_swimScrollMax) {
                    m_swimPoolScrollPx = m_swimScrollMax;
                    m_swimTick = 0;
                    m_swimState = 2;
                    m_swimWon = false;
                    refreshSwimDisplayExample(true);
                    finishWordRound(false, false, false);
                }
            } else if (m_swimState == 2) {
                if (m_swimTick < m_swimState2Ticks) {
                    int rivalMul = m_swimWon ? 1 : 2;
                    int petMul = m_swimWon ? 2 : 1;
                    m_swimRivalX = (m_swimTick * rivalMul * 160) / m_swimState2Ticks + 68;
                    m_swimPetX = (m_swimTick * petMul * 160) / m_swimState2Ticks + 20;
                } else {
                    ++m_qIndex;
                    setupRound();
                    break;
                }
            }
        }
    } else if (m_venue == VenueKind::BalanceGame) {
        // 1:1 with BalanceWnd::TimeOut (BalanceWnd.c:930-1011)
        if (m_balanceEraserFlashTimer > 0.0) {
            m_balanceEraserFlashTimer = std::max(0.0, m_balanceEraserFlashTimer - dt);
            if (m_balanceEraserFlashTimer <= 0.0 && m_balanceEraserMode == 2) {
                m_balanceEraserMode = 0;
            }
        }
        if (m_balanceWaitingNext) {
            m_balancePostDelay -= dt;
            if (m_balancePostDelay <= 0.0) {
                m_balanceWaitingNext = false;
                ++m_qIndex;
                setupRound();
            }
            return;
        }
        double step = (m_balanceState == 2) ? 0.01 : 0.1;
        m_balanceTickAccum += dt;
        while (m_balanceTickAccum + 1e-9 >= step) {
            m_balanceTickAccum = std::max(0.0, m_balanceTickAccum - step);
            ++m_balanceTick;
            m_balanceObsTopX = m_balanceObsTopStartX - (m_balanceObsTravelDist * m_balanceTick) / m_balanceMaxTicks;
            m_balanceObsBotX = (m_balanceObsTopStartX - m_balanceObsDeltaX) -
                               (m_balanceObsTravelDist * m_balanceTick) / m_balanceMaxTicks;
            if (m_balanceState == 0) {
                if (m_balanceTick == 16) {
                    m_balanceHandVisible = 0;
                    m_balanceTick = 1;
                    m_balanceState = 1;
                } else {
                    if (m_balanceTick >= 7 && m_balanceTick <= 13) {
                        m_balanceHandVisible = 1;
                        m_balanceHandX = m_balanceTick + 30;
                        m_balanceHandY = 128;
                        m_balanceWordMode = 1;
                    }
                    if (m_balanceTick >= 12 && m_balanceTick <= 14) {
                        m_balanceHandVisible = 1;
                        m_balanceHandX = m_balanceObsBotX + 5;
                        m_balanceHandY = m_balancePetY - 20;
                        m_balanceObsVis = 2;
                    }
                    if (m_balanceTick >= 15 && m_balanceTick <= 17) {
                        m_balanceHandX = m_balanceObsTopX + 5;
                        m_balanceHandY = m_balanceRivalY - 20;
                        m_balanceObsVis = 1;
                    }
                }
                m_balanceObsTopX = m_balanceObsTopStartX;
                m_balanceObsBotX = m_balanceObsTopStartX - m_balanceObsDeltaX;
            } else {
                if (m_balanceTick > m_balanceMaxTicks) {
                    m_balanceState = 2;
                    if (m_balanceResult == 0) {
                        checkBalanceWord();
                    }
                    m_balanceWordMode = 2;
                    m_balanceEraserMode = 0;
                    m_balanceWaitingNext = true;
                    m_balancePostDelay = 0.5;
                    if (!m_balanceHitPlayed) {
                        m_balanceHitPlayed = true;
                        if (m_host.onPlayGameSound) m_host.onPlayGameSound("icons/sound/balance_hit.mp3");
                    }
                    break;
                } else {
                    m_balanceBgScrollX =
                        m_balanceBgBaseScrollX + (m_balanceObsTravelDist * m_balanceTick) / m_balanceMaxTicks;
                    if (m_balanceTick >= m_balanceMaxTicks &&
                        (m_balanceObsVis == 2 || m_balanceObsVis == 3) && !m_balanceHitPlayed) {
                        m_balanceHitPlayed = true;
                        if (m_host.onPlayGameSound) m_host.onPlayGameSound("icons/sound/balance_hit.mp3");
                    }
                }
            }
        }
    } else if (m_venue == VenueKind::MusicGame && m_readyStarted) {
        if (m_schoolSub == SchoolSubMode::Piano) {
            if (m_musicReplayMode == 1) {
                // 1:1 with MusicianMainWnd::OnMp3CheckTimer (200ms polling until QPetSoundPlayer::IsIdle)
                m_musicReplayAccum += dt;
                if (m_musicReplayAccum + 1e-9 >= 0.2) {
                    m_musicReplayAccum = std::fmod(m_musicReplayAccum, 0.2);
                    bool idle = !m_host.isGameSoundIdle || m_host.isGameSoundIdle();
                    if (idle) {
                        m_musicReplayMode = 0;
                        finishWordRound(true, false, true);
                    }
                }
            } else if (m_musicReplayMode == 2) {
                // 1:1 with MusicianMainWnd::OnTimer (10ms tick replaying pressed keys along .ti timestamps)
                m_musicReplayAccum += dt;
                while (m_musicReplayAccum + 1e-9 >= 0.01) {
                    m_musicReplayAccum = std::max(0.0, m_musicReplayAccum - 0.01);
                    ++m_musicManualTick;
                    if (m_musicManualIdx < static_cast<int>(m_musicTimeInfo.size()) &&
                        m_musicManualIdx < static_cast<int>(m_musicPressedKeys.size())) {
                        int targetTick = m_musicTimeInfo[static_cast<size_t>(m_musicManualIdx)].timeMs / 10;
                        if (m_musicManualTick < targetTick) continue;
                        int pk = m_musicPressedKeys[static_cast<size_t>(m_musicManualIdx)];
                        m_musicKeyFlash = pk;
                        m_musicFlashTimer = 0.16;
                        if (m_host.onPlayGameSound) {
                            m_host.onPlayGameSound("icons/Musician/钢琴游戏单音—" + std::to_string(pk + 1) + ".mp3");
                        }
                        ++m_musicManualIdx;
                        if (m_musicManualIdx >= static_cast<int>(m_musicTimeInfo.size()) ||
                            m_musicManualIdx >= static_cast<int>(m_musicPressedKeys.size())) {
                            m_musicReplayMode = 0;
                            finishWordRound(false, false, true);
                            break;
                        }
                    } else {
                        m_musicReplayMode = 0;
                        finishWordRound(false, false, true);
                        break;
                    }
                }
            }
        } else if (m_schoolSub == SchoolSubMode::Drum && m_drumRolling) {
            // 1:1 with QDrumRoll::OnTimer (30ms tick, +30ms scroll per tick)
            m_drumTickAccum += dt;
            while (m_drumTickAccum + 1e-9 >= 0.03) {
                m_drumTickAccum = std::max(0.0, m_drumTickAccum - 0.03);
                m_drumScrollMs += 30;
                if (isDrumRollEnd()) {
                    finishDrumPlay();
                    break;
                }
            }
        }
    } else if (m_venue == VenueKind::CultureGame && m_readyStarted) {
        if (m_schoolSub == SchoolSubMode::Line && m_lineResultTimer > 0.0) {
            m_lineResultTimer -= dt;
            if (m_lineResultTimer <= 0.0) {
                m_lineResultTimer = 0.0;
                finishWordRound(m_lineResultRight, false, true);
            }
        } else if (m_schoolSub == SchoolSubMode::Eraser && m_eraserJudgePhase > 0) {
            m_eraserJudgeTimer += dt;
            if (m_eraserJudgePhase == 1 && m_eraserJudgeTimer >= 0.2) {
                m_eraserJudgePhase = 2;
            }
            if (m_eraserJudgeTimer >= 2.0) {
                m_eraserJudgePhase = 0;
                m_eraserJudgeTimer = 0.0;
                finishWordRound(m_eraserJudgeRight, false, true);
            }
        }
    } else if (m_venue == VenueKind::SportsGame && m_readyStarted) {
        if (m_schoolSub == SchoolSubMode::Basket) {
            m_basketTickAccum += dt;
            while (m_basketTickAccum + 1e-9 >= 0.03) {
                m_basketTickAccum = std::max(0.0, m_basketTickAccum - 0.03);
                if (m_basketState == 0 || m_basketState == 6 || m_basketState == 10) {
                    m_basketMoveY -= 2;
                    if (m_basketMoveY < 121) m_basketMoveY = 227;
                    m_basketBlinkTick = (m_basketBlinkTick + 1) % 8;
                } else if (m_basketState == 1) {
                    if (m_basketShotRight) {
                        if (m_basketBallRising) {
                            m_basketBallY -= 5;
                            if (m_basketBallY < 60) m_basketBallRising = false;
                        } else {
                            m_basketBallY += 5;
                            if (m_basketBallY > 120) {
                                ++m_basketBlankCursor;
                                if (m_basketBlankCursor >= static_cast<int>(m_basketBlankPositions.size())) {
                                    m_basketState = 14;
                                    m_basketResultTick = 0;
                                } else {
                                    generateBasketChoicesForCurrentBlank();
                                    m_basketState = (m_basketBlankCursor == 1) ? 6 : 10;
                                    m_basketMoveY = 227;
                                    m_basketBallX = 120;
                                    m_basketBallY = 200;
                                    m_basketBallRising = true;
                                }
                            }
                        }
                    } else {
                        m_basketBallX -= 3;
                        m_basketBallY -= 5;
                        if (m_basketBallY < 120) {
                            m_basketState = 15;
                            m_basketResultTick = 0;
                        }
                    }
                } else if (m_basketState == 14 || m_basketState == 15) {
                    ++m_basketResultTick;
                    if (m_basketResultTick == 15 && m_host.onPlayGameSound) {
                        m_host.onPlayGameSound((m_basketState == 14)
                                                   ? "icons/sound/小游戏——体育课胜利音效.mp3"
                                                   : "icons/sound/小游戏——体育课失败音效.mp3");
                    }
                    if (m_basketResultTick >= 50) {
                        if (m_basketState == 14) {
                            if (m_host.onStopGameSound) m_host.onStopGameSound();
                            if (m_host.onPlayWordSound && m_qIndex < static_cast<int>(m_roundWords.size())) {
                                m_host.onPlayWordSound(m_roundWords[static_cast<size_t>(m_qIndex)].word);
                            }
                            finishWordRound(true, false, true);
                        } else {
                            finishWordRound(false, false, true);
                        }
                        break;
                    }
                }
            }
        } else if (m_schoolSub == SchoolSubMode::Baseball) {
            if (m_baseState == 3) {
                m_baseTickAccum += dt;
                while (m_baseTickAccum + 1e-9 >= 0.025) {
                    m_baseTickAccum = std::max(0.0, m_baseTickAccum - 0.025);
                    m_baseBallY -= 2;
                    m_baseTextY -= 2;
                    bool upper = (m_baseFlightLane == 4)
                                     ? (m_baseBallY < 160 && m_baseBallY > 139)
                                     : (m_baseBallY < 150 && m_baseBallY > 139);
                    int dx = upper ? kBaseFlightDxUpper[m_baseFlightLane] : kBaseFlightDxLower[m_baseFlightLane];
                    m_baseBallX += dx;
                    m_baseTextX += dx;
                    if (m_baseBallY < 141) {
                        m_baseState = m_baseShotRight ? 7 : 9;
                        m_baseResultTick = 0;
                        m_baseTickAccum = 0.0;
                        break;
                    }
                }
            } else if (m_baseState == 7 || m_baseState == 9) {
                m_baseTickAccum += dt;
                while (m_baseTickAccum + 1e-9 >= 0.03) {
                    m_baseTickAccum = std::max(0.0, m_baseTickAccum - 0.03);
                    ++m_baseResultTick;
                    if (m_baseResultTick == 15 && m_host.onPlayGameSound) {
                        m_host.onPlayGameSound((m_baseState == 7)
                                                   ? "icons/sound/小游戏——体育课胜利音效.mp3"
                                                   : "icons/sound/小游戏——体育课失败音效.mp3");
                    }
                    if (m_baseResultTick >= 50) {
                        if (m_baseState == 7) {
                            if (m_host.onStopGameSound) m_host.onStopGameSound();
                            if (m_host.onPlayWordSound && m_qIndex < static_cast<int>(m_roundWords.size())) {
                                m_host.onPlayWordSound(m_roundWords[static_cast<size_t>(m_qIndex)].word);
                            }
                        }
                        finishWordRound(m_baseState == 7, false, true);
                        break;
                    }
                }
            }
        }
    }
}

void MiniGameManager::render() {
    if (!m_active || !m_host.renderer) return;

    if (m_stage == MiniGameStage::ReviewSelectPnum) renderReviewSelectPnum();
    else if (m_stage == MiniGameStage::ReviewSelectLesson) renderReviewSelectLesson();
    else if (m_stage == MiniGameStage::SelectGrade) renderSelectGrade();
    else if (m_stage == MiniGameStage::SelectLesson) renderSelectLesson();
    else if (m_stage == MiniGameStage::EditWords) renderEditWords();
    else if (m_stage == MiniGameStage::Playing) renderPlaying();
    else renderResult();

    if (m_helpPopup.isOpen()) renderHelpOverlay();
}

void MiniGameManager::renderHelpOverlay() {
    SDL_Texture* bg = fileTex("icons/comm_help_back.png");
    SDL_Texture* slider = fileTex("icons/comm_help_slider.png");
    m_helpPopup.render(m_host.renderer, m_host.text, bg, slider);
}

void MiniGameManager::renderReviewSelectPnum() {
    SDL_Rect full{0, 0, 320, 240};
    if (SDL_Texture* bg = nsrTex(0x8B)) {
        SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
    }

    static constexpr uint32_t kAnimIds[17] = {
        0x86, 0x7A, 0x7B, 0x7C, 0x87, 0x7D, 0x7E, 0x7F, 0x88,
        0x80, 0x81, 0x82, 0x89, 0x83, 0x84, 0x85, 0x8A
    };
    static constexpr SDL_Point kAnimPos[17] = {
        {129, 12}, {115, 57}, {105, 82}, {108, 110}, {109, 123}, {156, 175}, {189, 184}, {220, 180},
        {236, 133}, {278, 130}, {287, 103}, {286, 75}, {254, 24}, {236, 27}, {208, 36}, {194, 57}, {171, 72}
    };
    int aIdx = std::clamp(m_reviewAnimIdx, 0, 16);
    int aw = 0, ah = 0;
    if (SDL_Texture* atex = nsrTex(kAnimIds[aIdx], &aw, &ah)) {
        SDL_Rect adst{kAnimPos[aIdx].x, kAnimPos[aIdx].y, aw, ah};
        SDL_RenderCopy(m_host.renderer, atex, nullptr, &adst);
    }

    const SDL_Color blackInk{0, 0, 0, 255};
    m_host.text->drawText(m_host.renderer, std::to_string(m_reviewReport.stageWordCount(0)),
                          135 + 21, 66, 11, blackInk, false, 0, true);
    m_host.text->drawText(m_host.renderer, std::to_string(m_reviewReport.stageWordCount(1)),
                          112 + 21, 177, 11, blackInk, false, 0, true);
    m_host.text->drawText(m_host.renderer, std::to_string(m_reviewReport.stageWordCount(2)),
                          239 + 21, 187, 11, blackInk, false, 0, true);
    {
        std::string s3 = std::to_string(m_reviewReport.stageWordCount(3));
        int tw = 0, th = 0;
        m_host.text->measureText(s3, 11, false, 0, tw, th);
        m_host.text->drawText(m_host.renderer, s3, 251 + 36 - tw, 77, 11, blackInk, false, 0, false);
    }
}

void MiniGameManager::renderReviewSelectLesson() {
    SDL_Rect full{0, 0, 320, 240};
    uint32_t bgId = 0x9C;
    if (m_venue == VenueKind::CultureGame) bgId = 0x9D;
    else if (m_venue == VenueKind::SportsGame) bgId = 0x9E;
    if (SDL_Texture* bg = nsrTex(bgId)) {
        SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
    }

    const auto& entries = m_reviewReport.stages[static_cast<size_t>(m_reviewStageIdx)];
    int total = static_cast<int>(entries.size());
    SDL_Texture* editIcon = nsrTex(0x79);

    for (int r = 0; r < 4; ++r) {
        int idx = m_reviewLessonScroll + r;
        if (idx >= total) break;
        int ry = 86 + r * 28;
        bool sel = (idx == m_reviewLessonIdx);
        if (sel) {
            SDL_SetRenderDrawColor(m_host.renderer, kListInk.r, kListInk.g, kListInk.b, 255);
            SDL_Rect hi{13, ry, 272, 26};
            SDL_RenderFillRect(m_host.renderer, &hi);
        }
        SDL_Color ink = sel ? kWhiteInk : kListInk;
        const auto& entry = entries[static_cast<size_t>(idx)];
        std::string lName = fitTextWidth(m_host.text, entry.lessonNameUtf8, 184, 12);
        m_host.text->drawText(m_host.renderer, lName, 18, ry + 7, 12, ink, false, 0, false);
        m_host.text->drawText(m_host.renderer, std::to_string(entry.dueWordIds.size()), 220, ry + 7, 11, ink,
                              false, 0, true);
        if (editIcon) {
            // Disabled/grayed edit icon in Review mode (ReviewSelectLessonWnd.c:412)
            SDL_SetTextureColorMod(editIcon, 150, 150, 150);
            SDL_SetTextureAlphaMod(editIcon, 160);
            SDL_Rect edst{256, ry + 3, 20, 20};
            SDL_RenderCopy(m_host.renderer, editIcon, nullptr, &edst);
            SDL_SetTextureColorMod(editIcon, 255, 255, 255);
            SDL_SetTextureAlphaMod(editIcon, 255);
        }
    }

    if (SDL_Texture* slider = nsrTex(0x10)) {
        int maxS = std::max(0, total - 4);
        int sy = 106 + ((maxS > 0) ? (m_reviewLessonScroll * (72 - 24)) / maxS : 0);
        SDL_Rect sdst{288, sy, 20, 24};
        SDL_RenderCopy(m_host.renderer, slider, nullptr, &sdst);
    }
}

void MiniGameManager::renderSelectGrade() {
    SDL_Rect full{0, 0, 320, 240};
    uint32_t bgId = 0x99;
    if (m_venue == VenueKind::CultureGame) bgId = 0x9A;
    else if (m_venue == VenueKind::SportsGame) bgId = 0x9B;
    if (SDL_Texture* bg = nsrTex(bgId)) {
        SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
    }

    if (!m_host.dict) return;
    const auto& grades = m_host.dict->grades();
    int total = static_cast<int>(grades.size());
    SDL_Texture* badgeScholar = nsrTex(0x02);
    SDL_Texture* badgeMaster = nsrTex(0x30);

    for (int r = 0; r < 4; ++r) {
        int idx = m_gradeScroll + r;
        if (idx >= total) break;
        int ry = 86 + r * 28;
        bool sel = (idx == m_gradeIdx);
        if (sel) {
            SDL_SetRenderDrawColor(m_host.renderer, kListInk.r, kListInk.g, kListInk.b, 255);
            SDL_Rect hi{13, ry, 272, 26};
            SDL_RenderFillRect(m_host.renderer, &hi);
        }
        SDL_Color ink = sel ? kWhiteInk : kListInk;
        const auto& grade = grades[static_cast<size_t>(idx)];
        std::string gName = fitTextWidth(m_host.text, grade.nameUtf8, 184, 12);
        m_host.text->drawText(m_host.renderer, gName, 18, ry + 7, 12, ink, false, 0, false);

        int totalWords = 0;
        int learnedWords = 0;
        int practiceSum = 0;
        for (const auto& l : grade.lessons) {
            totalWords += static_cast<int>(l.wordCount);
            if (m_host.lsrWordStates) {
                for (uint32_t i = 0; i < l.wordCount; ++i) {
                    auto it = m_host.lsrWordStates->find(l.firstWordId + i);
                    if (it != m_host.lsrWordStates->end() && it->second.practiceNum > 0) {
                        ++learnedWords;
                        practiceSum += std::min<int>(5, it->second.practiceNum);
                    }
                }
            }
        }
        int scholarPct = (totalWords > 0) ? (learnedWords * 100) / totalWords : 0;
        int masterPct = (totalWords > 0) ? std::min(100, (practiceSum * 20) / totalWords) : 0;

        if (scholarPct == 100 && badgeScholar) {
            SDL_Rect bdst{214, ry + 2, 28, 22};
            SDL_RenderCopy(m_host.renderer, badgeScholar, nullptr, &bdst);
        } else {
            m_host.text->drawText(m_host.renderer, std::to_string(scholarPct) + "%", 212, ry + 7, 11,
                                  ink, false, 0, false);
        }
        if (masterPct == 100 && badgeMaster) {
            SDL_Rect mdst{256, ry + 4, 22, 19};
            SDL_RenderCopy(m_host.renderer, badgeMaster, nullptr, &mdst);
        } else {
            m_host.text->drawText(m_host.renderer, std::to_string(masterPct) + "%", 254, ry + 7, 11,
                                  ink, false, 0, false);
        }
    }

    if (SDL_Texture* slider = nsrTex(0x10)) {
        int maxS = std::max(0, total - 4);
        int sy = 106 + ((maxS > 0) ? (m_gradeScroll * (72 - 24)) / maxS : 0);
        SDL_Rect sdst{288, sy, 20, 24};
        SDL_RenderCopy(m_host.renderer, slider, nullptr, &sdst);
    }
}

void MiniGameManager::renderEditWords() {
    SDL_Rect full{0, 0, 320, 240};
    uint32_t bgId = 0x2A;
    if (m_venue == VenueKind::CultureGame) bgId = 0x28;
    else if (m_venue == VenueKind::SportsGame) bgId = 0x27;
    if (SDL_Texture* bg = nsrTex(bgId)) {
        SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
    }

    const CwjlLesson* lesson = currentLesson();
    if (!lesson || !m_host.dict) return;
    int total = static_cast<int>(lesson->wordCount);
    SDL_Texture* chkOn = nsrTex(0x29);
    SDL_Texture* chkOff = nsrTex(0x2B);

    for (int r = 0; r < 6; ++r) {
        int idx = m_editWordScroll + r;
        if (idx >= total) break;
        int ry = 42 + r * 25;
        bool sel = (idx == m_editWordIdx);
        if (sel) {
            SDL_SetRenderDrawColor(m_host.renderer, kListInk.r, kListInk.g, kListInk.b, 255);
            SDL_Rect hi{13, ry, 274, 24};
            SDL_RenderFillRect(m_host.renderer, &hi);
        }
        bool skipped = (idx < static_cast<int>(m_editWordSkipped.size())) &&
                       m_editWordSkipped[static_cast<size_t>(idx)];
        SDL_Texture* chk = skipped ? chkOff : chkOn;
        if (chk) {
            SDL_Rect cdst{13, ry, 25, 25};
            SDL_RenderCopy(m_host.renderer, chk, nullptr, &cdst);
        }
        uint32_t wid = lesson->firstWordId + static_cast<uint32_t>(idx);
        LsrWordState st = getWordStateCopy(wid);
        std::string wText = fitTextWidth(m_host.text, m_host.dict->readMainWord(wid), 124, 12);
        SDL_Color ink = sel ? kWhiteInk : kListInk;
        m_host.text->drawText(m_host.renderer, wText, 40, ry + 6, 12, ink, false, 0, false);
        m_host.text->drawText(m_host.renderer, std::to_string(st.practiceNum), 193, ry + 6, 11,
                              ink, false, 0, true);
        m_host.text->drawText(m_host.renderer, std::to_string(lsrCalIdExp(*lesson, st, false)),
                              238, ry + 6, 11, ink, false, 0, true);
        m_host.text->drawText(m_host.renderer, std::to_string(lsrCalIdGold(*lesson, st)),
                              272, ry + 6, 11, ink, false, 0, true);
    }

    if (editSkippedCount() >= total) {
        SDL_SetRenderDrawBlendMode(m_host.renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(m_host.renderer, 90, 90, 90, 140);
        SDL_Rect dis{243, 206, 56, 25};
        SDL_RenderFillRect(m_host.renderer, &dis);
        SDL_SetRenderDrawBlendMode(m_host.renderer, SDL_BLENDMODE_NONE);
    }

    if (SDL_Texture* slider = nsrTex(0x10)) {
        int maxS = std::max(0, total - 6);
        int sy = 60 + ((maxS > 0) ? (m_editWordScroll * (120 - 24)) / maxS : 0);
        SDL_Rect sdst{288, sy, 20, 24};
        SDL_RenderCopy(m_host.renderer, slider, nullptr, &sdst);
    }
}

void MiniGameManager::renderSelectLesson() {
    SDL_Rect full{0, 0, 320, 240};

    if (isArenaVenue(m_venue)) {
        uint32_t bgId = 0x0D;
        if (m_venue == VenueKind::SwimGame) bgId = 0x0E;
        else if (m_venue == VenueKind::BalanceGame) bgId = 0x0C;
        if (SDL_Texture* bg = nsrTex(bgId)) {
            SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
        }

        if (SDL_Texture* dot = nsrTex(0x0B)) {
            static constexpr int kDiffXs[3] = {91, 166, 239};
            SDL_Rect ddst{kDiffXs[std::clamp(m_difficulty, 0, 2)], 63, 17, 16};
            SDL_RenderCopy(m_host.renderer, dot, nullptr, &ddst);

            int subX = (m_submode == 0) ? 91 : 201;
            SDL_Rect sdst{subX, 88, 17, 16};
            SDL_RenderCopy(m_host.renderer, dot, nullptr, &sdst);
        }

        int total = static_cast<int>(m_flatLessons.size());
        for (int r = 0; r < 4; ++r) {
            int idx = m_flatScroll + r;
            if (idx >= total) break;
            int ry = 122 + r * 26;
            bool sel = (idx == m_flatIdx);
            if (sel) {
                SDL_SetRenderDrawColor(m_host.renderer, kListInk.r, kListInk.g, kListInk.b, 255);
                SDL_Rect hi{13, ry, 272, 24};
                SDL_RenderFillRect(m_host.renderer, &hi);
            }
            SDL_Color ink = sel ? kWhiteInk : kListInk;
            const auto& entry = m_flatLessons[static_cast<size_t>(idx)];
            std::string title = fitTextWidth(m_host.text, entry.labelUtf8, 234, 11);
            m_host.text->drawText(m_host.renderer, title, 20, ry + 6, 11, ink, false, 0, false);
            m_host.text->drawText(m_host.renderer, std::to_string(entry.wordCount), 266, ry + 6, 11,
                                  ink, false, 0, true);
        }

        if (SDL_Texture* slider = nsrTex(0x10)) {
            int maxS = std::max(0, total - 4);
            int sy = 141 + ((maxS > 0) ? (m_flatScroll * (67 - 24)) / maxS : 0);
            SDL_Rect sdst{288, sy, 20, 24};
            SDL_RenderCopy(m_host.renderer, slider, nullptr, &sdst);
        }
        return;
    }

    // StudySelectLessonWnd
    uint32_t bgId = 0x9C;
    if (m_venue == VenueKind::CultureGame) bgId = 0x9D;
    else if (m_venue == VenueKind::SportsGame) bgId = 0x9E;
    if (SDL_Texture* bg = nsrTex(bgId)) {
        SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
    }

    if (!m_host.dict || m_host.dict->grades().empty()) return;
    const auto& g = m_host.dict->grades()[static_cast<size_t>(m_gradeIdx)];
    int total = static_cast<int>(g.lessons.size());
    SDL_Texture* editIcon = nsrTex(0x79);

    for (int r = 0; r < 4; ++r) {
        int idx = m_lessonScroll + r;
        if (idx >= total) break;
        int ry = 86 + r * 28;
        bool sel = (idx == m_lessonIdx);
        if (sel) {
            SDL_SetRenderDrawColor(m_host.renderer, kListInk.r, kListInk.g, kListInk.b, 255);
            SDL_Rect hi{13, ry, 272, 26};
            SDL_RenderFillRect(m_host.renderer, &hi);
        }
        SDL_Color ink = sel ? kWhiteInk : kListInk;
        const auto& l = g.lessons[static_cast<size_t>(idx)];
        std::string lName = fitTextWidth(m_host.text, l.nameUtf8, 184, 12);
        m_host.text->drawText(m_host.renderer, lName, 18, ry + 7, 12, ink, false, 0, false);
        m_host.text->drawText(m_host.renderer, std::to_string(l.wordCount), 220, ry + 7, 11, ink,
                              false, 0, true);
        if (editIcon) {
            SDL_Rect edst{256, ry + 3, 20, 20};
            SDL_RenderCopy(m_host.renderer, editIcon, nullptr, &edst);
        }
    }

    if (SDL_Texture* slider = nsrTex(0x10)) {
        int maxS = std::max(0, total - 4);
        int sy = 106 + ((maxS > 0) ? (m_lessonScroll * (72 - 24)) / maxS : 0);
        SDL_Rect sdst{288, sy, 20, 24};
        SDL_RenderCopy(m_host.renderer, slider, nullptr, &sdst);
    }
}

void MiniGameManager::renderPlaying() {
    switch (m_venue) {
        case VenueKind::ShotGame: renderShotGame(); break;
        case VenueKind::SwimGame: renderSwimGame(); break;
        case VenueKind::BalanceGame: renderBalanceGame(); break;
        case VenueKind::HornorRoom: renderHornorRoom(); break;
        case VenueKind::MusicGame:
            if (m_schoolSub == SchoolSubMode::Piano) renderPianoGame();
            else renderDrumGame();
            break;
        case VenueKind::CultureGame:
            if (m_schoolSub == SchoolSubMode::Line) renderLineGame();
            else renderEraserGame();
            break;
        case VenueKind::SportsGame:
            if (m_schoolSub == SchoolSubMode::Basket) renderBasketGame();
            else renderBaseballGame();
            break;
    }

    if (m_inExciseResult) {
        renderExcisePopup();
    }
}

void MiniGameManager::renderExcisePopup() {
    if (m_exciseShowCard) {
        SDL_Rect full{0, 0, 320, 240};
        if (SDL_Texture* cardBg = nsrTex(0xB5)) {
            SDL_RenderCopy(m_host.renderer, cardBg, nullptr, &full);
        }
        if (m_qIndex < static_cast<int>(m_roundWords.size())) {
            const CwjlWord& w = m_roundWords[static_cast<size_t>(m_qIndex)];
            std::string phon = !w.phoneticUtf8.empty()
                                   ? w.phoneticUtf8
                                   : (m_host.sysDict ? m_host.sysDict->getPhon(w.word) : std::string{});
            std::string title = phon.empty() ? w.word : (w.word + " " + phon);
            m_host.text->drawText(m_host.renderer, title, 42, 16, 13, kDarkInk, true, 0, false);
            if (m_wordCardTab == 6) {
                if (m_wordPicTex) {
                    int dw = std::min(180, m_wordPicW);
                    int dh = std::min(140, m_wordPicH);
                    SDL_Rect dst{(320 - dw) / 2, (240 - dh) / 2, dw, dh};
                    SDL_RenderCopy(m_host.renderer, m_wordPicTex, nullptr, &dst);
                }
            } else {
                std::string body;
                auto appendRelated = [&](const std::vector<CwjlRelatedWord>& items) {
                    for (size_t i = 0; i < items.size(); ++i) {
                        std::string rw = m_host.dict ? m_host.dict->resolveRelatedWord(items[i]) : items[i].wordUtf8;
                        if (rw.empty()) continue;
                        if (!body.empty()) body += "\n";
                        body += rw;
                    }
                };
                if (m_wordCardTab == 0) body = w.explanationUtf8;
                else if (m_wordCardTab == 1) appendRelated(w.fanYiWords);
                else if (m_wordCardTab == 2) appendRelated(w.jinYiWords);
                else if (m_wordCardTab == 3) appendRelated(w.tongYinWords);
                else if (m_wordCardTab == 4) appendRelated(w.xingJinWords);
                else if (m_wordCardTab == 5) body = w.exampleUtf8;
                m_host.text->drawText(m_host.renderer, body, 16, 46, 11, kDarkInk, false, 288, false);
            }
        }
        return;
    }

    int dw = 226, dh = 149;
    SDL_Texture* bg = nsrTex(0x2E, &dw, &dh);
    int dx = (320 - dw) / 2;
    int dy = (240 - dh) / 2;
    if (bg) {
        SDL_Rect dst{dx, dy, dw, dh};
        SDL_RenderCopy(m_host.renderer, bg, nullptr, &dst);
    }

    if (m_qIndex < static_cast<int>(m_roundWords.size())) {
        const std::string& w = m_roundWords[static_cast<size_t>(m_qIndex)].word;
        m_host.text->drawText(m_host.renderer, "单词: " + w, dx + 10, dy + 58, 12, kDarkInk, false,
                              194, false);
    }

    if (m_lastAnswerCorrect) {
        int dispGold = 0;
        int dispExp = 0;
        if (m_qIndex >= 0 && m_qIndex < static_cast<int>(m_records.size())) {
            dispGold = m_records[static_cast<size_t>(m_qIndex)].gold;
            dispExp = m_records[static_cast<size_t>(m_qIndex)].exp;
        }
        m_host.text->drawText(m_host.renderer, "恭喜！回答正确", dx + 10, dy + 31, 13, kGreenInk, true,
                              0, false);
        m_host.text->drawText(m_host.renderer, "奖励:", dx + 10, dy + 86, 11, kDarkInk, false, 0, false);
        if (SDL_Texture* gIco = nsrTex(0x04)) {
            SDL_Rect gr{dx + 52, dy + 84, 22, 21};
            SDL_RenderCopy(m_host.renderer, gIco, nullptr, &gr);
        }
        m_host.text->drawText(m_host.renderer, "+" + std::to_string(dispGold), dx + 80, dy + 86, 12,
                              kDarkInk, true, 0, false);
        if (SDL_Texture* eIco = nsrTex(0x03)) {
            SDL_Rect er{dx + 140, dy + 81, 21, 28};
            SDL_RenderCopy(m_host.renderer, eIco, nullptr, &er);
        }
        m_host.text->drawText(m_host.renderer, "+" + std::to_string(dispExp), dx + 168, dy + 86, 12,
                              kDarkInk, true, 0, false);
    } else {
        m_host.text->drawText(m_host.renderer, "拼写有误！", dx + 10, dy + 31, 13, kRedInk, true,
                              0, false);
        m_host.text->drawText(m_host.renderer, "可以点击【重来】再试一次", dx + 10, dy + 86, 11, kDarkInk,
                              false, 194, false);
        if (SDL_Texture* redoBtn = nsrTex(0x2D)) {
            SDL_Rect br{dx + 9, dy + 117, 68, 27};
            SDL_RenderCopy(m_host.renderer, redoBtn, nullptr, &br);
        }
    }

    if (SDL_Texture* cardBtn = nsrTex(0x2F)) {
        SDL_Rect cr{dx + 80, dy + 117, 68, 27};
        SDL_RenderCopy(m_host.renderer, cardBtn, nullptr, &cr);
    }
    if (SDL_Texture* nextBtn = nsrTex(0x2C)) {
        SDL_Rect nr{dx + 151, dy + 117, 68, 27};
        SDL_RenderCopy(m_host.renderer, nextBtn, nullptr, &nr);
    }
}

void MiniGameManager::renderShotGame() {
    SDL_Rect full{0, 0, 320, 240};
    if (SDL_Texture* bg = nsrTex(0xA0)) {
        SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
    }

    // Disabled dimming on NextLine (222,7,17,17) and PlaySound (247,4,23,23) per ShotGameWnd::doWord
    SDL_SetRenderDrawBlendMode(m_host.renderer, SDL_BLENDMODE_BLEND);
    if (m_explLines.size() < 2) {
        SDL_SetRenderDrawColor(m_host.renderer, 90, 90, 90, 140);
        SDL_Rect nr{222, 7, 17, 17};
        SDL_RenderFillRect(m_host.renderer, &nr);
    }
    if (!m_shotCanSound) {
        SDL_SetRenderDrawColor(m_host.renderer, 90, 90, 90, 140);
        SDL_Rect sr{247, 4, 23, 23};
        SDL_RenderFillRect(m_host.renderer, &sr);
    }
    SDL_SetRenderDrawBlendMode(m_host.renderer, SDL_BLENDMODE_NONE);

    // Top-left explanation box (8, 6, 213, 19)
    if (!m_explLines.empty()) {
        std::string line = m_explLines[static_cast<size_t>(m_explPage % static_cast<int>(m_explLines.size()))];
        m_host.text->drawText(m_host.renderer, fitTextWidth(m_host.text, line, 206, 11), 8, 9, 11,
                              kDarkInk, false, 0, false);
    }

    // Left word picture inside (7, 40, 120, 120) per ShotGameWnd::paintEvent:208-233
    SDL_Texture* pic = m_wordPicTex;
    int pw = m_wordPicW;
    int ph = m_wordPicH;
    if (!pic) {
        std::string fb = "icons/line/back_pix0" + std::to_string(std::clamp(m_host.petSpecies, 1, 3)) + ".png";
        pic = fileTex(fb, &pw, &ph);
    }
    if (pic && pw > 0 && ph > 0) {
        int sx = (pw < 121) ? 0 : (pw - 120) / 2;
        int dx = (pw < 121) ? (120 - pw) / 2 : 0;
        int cw = (pw < 121) ? pw : 120;
        int sy = (ph < 121) ? 0 : (ph - 120) / 2;
        int dy = (ph < 121) ? (120 - ph) / 2 : 0;
        int ch = (ph < 121) ? ph : 120;
        SDL_Rect src{sx, sy, cw, ch};
        SDL_Rect dst{dx + 7, dy + 40, cw, ch};
        SDL_RenderCopy(m_host.renderer, pic, &src, &dst);
    }

    // Launcher / Flying sprite on bottom grass track (y=175)
    int aw = 39, ah = 50;
    if (SDL_Texture* actor = nsrTex(m_shotActorSprite, &aw, &ah)) {
        SDL_Rect adst{m_shotPetX, 175, aw, ah};
        SDL_RenderCopy(m_host.renderer, actor, nullptr, &adst);
    }

    // Bullet sprite 0x37 at (petX + 10, petY + 11) whenever chosen == correct (ShotGameWnd.c:237-241)
    if (m_chosenOptIdx == m_correctOptIdx) {
        int bw = 18, bh = 17;
        if (SDL_Texture* bullet = nsrTex(0x37, &bw, &bh)) {
            SDL_Rect bdst{m_shotPetX + 10, 175 + 11, bw, bh};
            SDL_RenderCopy(m_host.renderer, bullet, nullptr, &bdst);
        }
    }

    // Right blackboard area (150, 40, 160, 120)
    if (m_shotState == 0) {
        int tw = 0, th = 0;
        m_host.text->measureText("准备射击...", 13, true, 0, tw, th);
        int ry = 40 + std::max(0, (120 - th) / 2);
        m_host.text->drawText(m_host.renderer, "准备射击...", 230, ry, 13, kWhiteInk, true, 0, true);
    } else {
        for (int i = 0; i < 3; ++i) {
            SDL_Color col = kWhiteInk;
            if (m_shotState == 2) {
                if (i == m_correctOptIdx) col = SDL_Color{0, 255, 0, 255};
                else if (i == m_chosenOptIdx) col = SDL_Color{255, 0, 0, 255};
            }
            const std::string& optText = m_options[static_cast<size_t>(i)];
            int tw = 0, th = 0;
            m_host.text->measureText(optText, m_shotOptFontSize, true, 0, tw, th);
            int oy = 40 + i * 40 + std::max(0, (40 - th) / 2);
            m_host.text->drawText(m_host.renderer, optText, 230, oy, m_shotOptFontSize, col, true, 0, true);
        }
        if (m_shotState == 2) {
            if (m_chosenOptIdx == m_correctOptIdx) {
                int hw = 21, hh = 15;
                if (SDL_Texture* hit = nsrTex(0x36, &hw, &hh)) {
                    SDL_Rect hr{289, m_chosenOptIdx * 40 + 52, hw, hh};
                    SDL_RenderCopy(m_host.renderer, hit, nullptr, &hr);
                }
            } else if (m_chosenOptIdx >= 0) {
                int mw = 17, mh = 15;
                if (SDL_Texture* miss = nsrTex(0x78, &mw, &mh)) {
                    SDL_Rect mr{289, m_chosenOptIdx * 40 + 54, mw, mh};
                    SDL_RenderCopy(m_host.renderer, miss, nullptr, &mr);
                }
            }
        }
    }
}

void MiniGameManager::renderSwimGame() {
    int poolW = 640, poolH = 240;
    if (SDL_Texture* pool = nsrTex(0xA8, &poolW, &poolH)) {
        int srcX = std::clamp(m_swimPoolScrollPx, 0, std::max(0, poolW - 320));
        int drawH = std::min(poolH, 240);
        SDL_Rect src{srcX, 0, 320, drawH};
        SDL_Rect dst{0, 0, 320, drawH};
        SDL_RenderCopy(m_host.renderer, pool, &src, &dst);
    }

    int rw = 48, rh = 46;
    if (SDL_Texture* rival = nsrTex(0x05, &rw, &rh)) {
        SDL_Rect rd{m_swimRivalX, 44, rw, rh};
        SDL_RenderCopy(m_host.renderer, rival, nullptr, &rd);
    }

    uint32_t frameA = 0xB3, frameB = 0xB4;
    if (m_host.petSpecies == 2) { frameA = 0x25; frameB = 0x26; }
    else if (m_host.petSpecies == 3) { frameA = 0x00; frameB = 0x01; }
    int pw = 70, ph = 70;
    if (SDL_Texture* swimPet = nsrTex(((m_swimTick & 1) == 0) ? frameA : frameB, &pw, &ph)) {
        SDL_Rect pd{m_swimPetX, 59, pw, ph};
        SDL_RenderCopy(m_host.renderer, swimPet, nullptr, &pd);
    }

    SDL_Rect full{0, 0, 320, 240};
    if (SDL_Texture* frame = nsrTex(0xA3)) {
        SDL_RenderCopy(m_host.renderer, frame, nullptr, &full);
    }

    // Authentic Swim buttons (SwimGameWnd.c:687-711)
    if (SDL_Texture* snd = nsrTex(m_swimCanSound ? 0xAEu : 0xAFu)) {
        SDL_Rect r{240, 5, 21, 21};
        SDL_RenderCopy(m_host.renderer, snd, nullptr, &r);
    }
    if (SDL_Texture* hlp = nsrTex(0xAD)) {
        SDL_Rect r{266, 5, 21, 21};
        SDL_RenderCopy(m_host.renderer, hlp, nullptr, &r);
    }
    if (SDL_Texture* qt = nsrTex(0xAA)) {
        SDL_Rect r{292, 5, 21, 21};
        SDL_RenderCopy(m_host.renderer, qt, nullptr, &r);
    }
    if (SDL_Texture* bs = nsrTex(0xA1)) {
        SDL_Rect r{265, 141, 55, 50};
        SDL_RenderCopy(m_host.renderer, bs, nullptr, &r);
    }

    if (m_qIndex < static_cast<int>(m_roundWords.size())) {
        m_host.text->drawText(m_host.renderer, m_roundWords[static_cast<size_t>(m_qIndex)].explanationUtf8,
                              114, 42, 12, kWhiteInk, false, 190, false);
    }

    // Middle box (7, 141, 255, 49): blanked English example sentence (SwimGameWnd.c:102-103)
    {
        int tw = 0, th = 0;
        m_host.text->measureText(m_swimDisplayExample, 12, false, 251, tw, th);
        int ey = 141 + std::max(0, (49 - th) / 2);
        m_host.text->drawText(m_host.renderer, m_swimDisplayExample, 9, ey, 12,
                              SDL_Color{0, 0, 0, 255}, false, 251, false);
    }

    if (m_swimState == 1) {
        static constexpr uint32_t kBtnIds[8] = {0xA4, 0xA5, 0xA6, 0xA7, 0xA7, 0xA6, 0xA5, 0xA4};
        for (int i = 0; i < 8; ++i) {
            char ch = m_swimButtons[static_cast<size_t>(i)];
            if (ch == '\0') continue;
            int bx = i * 38 + 12;
            if (SDL_Texture* btex = nsrTex(kBtnIds[i])) {
                SDL_Rect bd{bx, 194, 28, 40};
                SDL_RenderCopy(m_host.renderer, btex, nullptr, &bd);
            }
            std::string label(1, ch);
            int tw = 0, th = 0;
            m_host.text->measureText(label, 24, true, 0, tw, th);
            int ly = 194 + std::max(0, (40 - th) / 2);
            m_host.text->drawText(m_host.renderer, label, bx + 14, ly, 24, kDarkInk, true, 0, true);
        }
    } else {
        // State == 2: hide all 8 buttons; draw full target word in 24pt bold RGB(0,255,0) / RGB(255,0,0)
        SDL_Color ink = m_swimWon ? SDL_Color{0, 255, 0, 255} : SDL_Color{255, 0, 0, 255};
        int tw = 0, th = 0;
        m_host.text->measureText(m_swimTargetWord, 24, true, 0, tw, th);
        int wy = 194 + std::max(0, (40 - th) / 2);
        m_host.text->drawText(m_host.renderer, m_swimTargetWord, 12 + 295 / 2, wy, 24, ink, true, 0, true);
    }
}

void MiniGameManager::renderBalanceGame() {
    // 1. Scrolling beam_bg.png at y=10 (BalanceWnd.c:237-239)
    int bw = 800, bh = 155;
    if (SDL_Texture* beamBg = fileTex("icons/balance/beam_bg.png", &bw, &bh)) {
        int maxOff = std::max(0, bw - 320);
        int srcX = std::clamp(m_balanceBgScrollX, 0, maxOff);
        SDL_Rect src{srcX, 0, std::min(320, bw - srcX), bh};
        SDL_Rect dst{0, 10, src.w, bh};
        SDL_RenderCopy(m_host.renderer, beamBg, &src, &dst);
    }

    // 2. Walking player pet & rival (BalanceWnd.c:240-261)
    int petFrame = (m_balanceState == 1 || m_balanceState == 2) ? (((m_balanceTick / 2) % 4) + 1) : 1;
    int walkStage = std::clamp((m_host.petLevel - 1) / 10 + 1, 1, 3);
    std::string petRel = "icons/walk_animation/pet" +
                         std::to_string(std::clamp(m_host.petSpecies, 1, 3)) +
                         "_level_" + std::to_string(walkStage) + "_right_" + std::to_string(petFrame) + ".png";
    int pw = 40, ph = 40;
    if (SDL_Texture* petTex = fileTex(petRel, &pw, &ph)) {
        SDL_Rect pd{m_balancePetX, m_balancePetY, pw, ph};
        SDL_RenderCopy(m_host.renderer, petTex, nullptr, &pd);
    }

    int rivalFrame = (m_balanceState == 1 || m_balanceState == 2) ? ((m_balanceTick / 2) % 3) : 0;
    int rw = 36, rh = 36;
    if (SDL_Texture* opTex = fileTex("icons/balance/pet_op" + std::to_string(rivalFrame) + ".png", &rw, &rh)) {
        SDL_Rect rd{m_balanceRivalX, m_balanceRivalY, rw, rh};
        SDL_RenderCopy(m_host.renderer, opTex, nullptr, &rd);
    }

    // 3. Obstacles & peng.png impact (BalanceWnd.c:262-319)
    int ow = 28, oh = 28;
    if (m_balanceObsVis == 2) {
        if (m_balanceTick < m_balanceMaxTicks) {
            if (SDL_Texture* botObs = fileTex(kBalanceObsPaths[m_balanceOpIdx][0], &ow, &oh)) {
                SDL_Rect od{m_balanceObsBotX, m_balanceObsBotY, ow, oh};
                SDL_RenderCopy(m_host.renderer, botObs, nullptr, &od);
            }
        } else if (SDL_Texture* peng = fileTex("icons/balance/peng.png", &ow, &oh)) {
            SDL_Rect pd{m_balanceObsBotX, m_balanceObsBotY, ow, oh};
            SDL_RenderCopy(m_host.renderer, peng, nullptr, &pd);
        }
    } else if (m_balanceObsVis == 3) {
        if (m_balanceTick < m_balanceMaxTicks) {
            if (SDL_Texture* topObs = fileTex(kBalanceObsPaths[m_balanceOpIdx][1], &ow, &oh)) {
                SDL_Rect od{m_balanceObsTopX, m_balanceObsTopY, ow, oh};
                SDL_RenderCopy(m_host.renderer, topObs, nullptr, &od);
            }
        } else if (SDL_Texture* peng = fileTex("icons/balance/peng.png", &ow, &oh)) {
            SDL_Rect pd{m_balanceObsTopX, m_balanceObsTopY, ow, oh};
            SDL_RenderCopy(m_host.renderer, peng, nullptr, &pd);
        }
    } else if (m_balanceObsVis == 1) {
        if (SDL_Texture* botObs = fileTex(kBalanceObsPaths[m_balanceOpIdx][0], &ow, &oh)) {
            SDL_Rect od{m_balanceObsBotX, m_balanceObsBotY, ow, oh};
            SDL_RenderCopy(m_host.renderer, botObs, nullptr, &od);
        }
        if (SDL_Texture* topObs = fileTex(kBalanceObsPaths[m_balanceOpIdx][1], &ow, &oh)) {
            SDL_Rect od{m_balanceObsTopX, m_balanceObsTopY, ow, oh};
            SDL_RenderCopy(m_host.renderer, topObs, nullptr, &od);
        }
    }

    // 4. Foreground frame.png + top-right native buttons (BalanceWnd.c:320, 1328-1354)
    SDL_Rect full{0, 0, 320, 240};
    SDL_Texture* fr = fileTex("icons/balance/frame.png");
    if (fr) {
        SDL_RenderCopy(m_host.renderer, fr, nullptr, &full);
    }
    if (SDL_Texture* b = fileTex(m_balanceCanSound ? "icons/balance/sound.png" : "icons/balance/sound_enable.png")) {
        SDL_Rect r{249, 5, 22, 23};
        SDL_RenderCopy(m_host.renderer, b, nullptr, &r);
    }
    if (SDL_Texture* b = fileTex("icons/balance/help.png")) {
        SDL_Rect r{272, 5, 22, 23};
        SDL_RenderCopy(m_host.renderer, b, nullptr, &r);
    }
    if (SDL_Texture* b = fileTex("icons/balance/quit.png")) {
        SDL_Rect r{295, 5, 22, 23};
        SDL_RenderCopy(m_host.renderer, b, nullptr, &r);
    }
    if (SDL_Texture* b = fileTex("icons/balance/explan_next.png")) {
        SDL_Rect r{221, 29, 19, 19};
        SDL_RenderCopy(m_host.renderer, b, nullptr, &r);
    }

    // Speech bubble lines at (19, 11) and (19, 27) (BalanceWnd.c:321-338)
    for (int l = 0; l < 2; ++l) {
        size_t li = static_cast<size_t>(m_explPage * 2 + l);
        if (li < m_explLines.size()) {
            m_host.text->drawText(m_host.renderer, m_explLines[li], 19, 11 + l * 16, 11, kDarkInk,
                                  false, 0, false);
        }
    }

    // Word tiles with live smear-erase (m_balanceWordMode == 1) or final answer (m_balanceWordMode == 2)
    int curX = 28;
    if (m_balanceWordMode == 1) {
        for (int i = 0; i < static_cast<int>(m_balanceTiles.size()); ++i) {
            char c = m_balanceTiles[static_cast<size_t>(i)];
            int tw = 16, th = 22;
            if (SDL_Texture* tt = fileTex(balanceTileRelPath(c), &tw, &th)) {
                SDL_Rect td{curX, 178, tw, th};
                SDL_RenderCopy(m_host.renderer, tt, nullptr, &td);
            } else {
                m_host.text->drawText(m_host.renderer, std::string(1, c), curX, 178, 16, kDarkInk, true, 0, false);
            }
            if (i == m_balanceSelectedIdx && fr) {
                for (const SDL_Rect& sr : m_balanceEraseRects) {
                    SDL_Rect tileBox{curX, 178, tw, th};
                    SDL_Rect clipped{};
                    if (SDL_IntersectRect(&sr, &tileBox, &clipped)) {
                        SDL_RenderCopy(m_host.renderer, fr, &clipped, &clipped);
                    }
                }
            }
            curX += tw;
        }
    } else if (m_balanceWordMode == 2) {
        SDL_Color ink = (m_balanceResult == 1) ? SDL_Color{0, 255, 0, 255} : SDL_Color{255, 0, 0, 255};
        m_host.text->drawText(m_host.renderer, m_balanceTargetWord, curX, 178, 24, ink, true, 0, false);
    }

    // Eraser overlay (BalanceWnd.c:366-388)
    if (m_balanceEraserMode == 1 && m_balanceState == 1) {
        int ew = 20, eh = 20;
        if (SDL_Texture* er = fileTex("icons/balance/eraser1.png", &ew, &eh)) {
            SDL_Rect ed{m_balanceEraserX, m_balanceEraserY, ew, eh};
            SDL_RenderCopy(m_host.renderer, er, nullptr, &ed);
        }
    } else if (m_balanceEraserMode == 2 && m_balanceState == 2) {
        int ew = 20, eh = 20;
        if (m_balanceResult == 1) {
            if (SDL_Texture* er = fileTex("icons/balance/eraser2.png", &ew, &eh)) {
                SDL_Rect ed{m_balanceObsBotX + 5, m_balanceObsBotY - 20, ew, eh};
                SDL_RenderCopy(m_host.renderer, er, nullptr, &ed);
            }
        } else if (m_balanceResult == 2) {
            if (SDL_Texture* er = fileTex("icons/balance/eraser3.png", &ew, &eh)) {
                SDL_Rect ed{m_balanceObsTopX + 5, m_balanceObsTopY - 20, ew, eh};
                SDL_RenderCopy(m_host.renderer, er, nullptr, &ed);
            }
        }
    }

    // Intro throwing hand overlay (BalanceWnd.c:389-393)
    if (m_balanceHandVisible == 1) {
        int hw = 121, hh = 110;
        if (SDL_Texture* ht = fileTex("icons/balance/hand.png", &hw, &hh)) {
            SDL_Rect hd{m_balanceHandX, m_balanceHandY, hw, hh};
            SDL_RenderCopy(m_host.renderer, ht, nullptr, &hd);
        }
    }
}

void MiniGameManager::renderHornorRoom() {
    SDL_Rect full{0, 0, 320, 240};
    if (SDL_Texture* bg = nsrTex(0x38)) {
        SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
    }

    // Close button (20, 206, 62, 26), Back arrow (249, 212, 20, 20), Forward arrow (280, 212, 20, 20)
    if (SDL_Texture* closeBtn = nsrTex(0x3D)) {
        SDL_Rect cr{20, 206, 62, 26};
        SDL_RenderCopy(m_host.renderer, closeBtn, nullptr, &cr);
    }
    int maxItems = std::max(std::min(10, m_host.honorCups), std::min(27, m_host.honorMedals));
    int maxPage = std::max(0, maxItems - 3);
    if (SDL_Texture* backBtn = nsrTex(m_honorPage > 0 ? 0x39u : 0x3Au)) {
        SDL_Rect br{249, 212, 20, 20};
        SDL_RenderCopy(m_host.renderer, backBtn, nullptr, &br);
    }
    if (SDL_Texture* fwdBtn = nsrTex(m_honorPage < maxPage ? 0x3Fu : 0x40u)) {
        SDL_Rect fr{280, 212, 20, 20};
        SDL_RenderCopy(m_host.renderer, fwdBtn, nullptr, &fr);
    }

    // Draw earned cups on shelf 1 (y=72..143)
    int cupTotal = std::min(10, m_host.honorCups);
    if (cupTotal > 0) {
        int start = std::min(m_honorPage, std::max(0, cupTotal - 3));
        int count = std::min(3, cupTotal - start);
        int cellW = 228 / count;
        for (int i = 0; i < count; ++i) {
            int cw = 40, ch = 70;
            if (SDL_Texture* ct = nsrTex(kCupPixIds[start + i], &cw, &ch)) {
                SDL_Rect dst{88 + i * cellW + (cellW - cw) / 2, 72 + (71 - ch) / 2, cw, ch};
                SDL_RenderCopy(m_host.renderer, ct, nullptr, &dst);
            }
        }
    }

    // Draw earned medals on shelf 2 (y=143..214)
    int medalTotal = std::min(27, m_host.honorMedals);
    if (medalTotal > 0) {
        int start = std::min(m_honorPage, std::max(0, medalTotal - 3));
        int count = std::min(3, medalTotal - start);
        int cellW = 228 / count;
        for (int i = 0; i < count; ++i) {
            int mw = 45, mh = 45;
            if (SDL_Texture* mt = nsrTex(kMedalPixIds[start + i], &mw, &mh)) {
                SDL_Rect dst{88 + i * cellW + (cellW - mw) / 2, 143 + (71 - mh) / 2, mw, mh};
                SDL_RenderCopy(m_host.renderer, mt, nullptr, &dst);
            }
        }
    }

    // HornorRoomItemWnd detail popup (nsrTex 0x3C, HornorRoomItemWnd.c:61-74)
    if (m_honorDetailIsCup >= 0) {
        int iw = 320, ih = 85;
        if (SDL_Texture* card = nsrTex(0x3C, &iw, &ih)) {
            SDL_Rect cd{0, 0, iw, ih};
            SDL_RenderCopy(m_host.renderer, card, nullptr, &cd);
        }
        uint32_t pixId = (m_honorDetailIsCup == 1)
                             ? kCupPixIds[std::clamp(m_honorDetailIdx, 0, 9)]
                             : kMedalPixIds[std::clamp(m_honorDetailIdx, 0, 26)];
        uint32_t txtId = (m_honorDetailIsCup == 1)
                             ? kCupTxtIds[std::clamp(m_honorDetailIdx, 0, 9)]
                             : kMedalTxtIds[std::clamp(m_honorDetailIdx, 0, 26)];
        int pw = 45, ph = 45;
        if (SDL_Texture* ico = nsrTex(pixId, &pw, &ph)) {
            SDL_Rect idst{2 + (74 - pw) / 2, 1 + (80 - ph) / 2, pw, ph};
            SDL_RenderCopy(m_host.renderer, ico, nullptr, &idst);
        }
        std::string desc = nsrTextUtf8(txtId);
        int tw = 0, th = 0;
        m_host.text->measureText(desc, 11, false, 241, tw, th);
        int ty = 1 + std::max(0, (78 - th) / 2);
        m_host.text->drawText(m_host.renderer, desc, 77, ty, 11, kWhiteInk, false, 241, false);
    }
}

void MiniGameManager::renderSchoolHeaderScrollBtns() {
    int pages = std::max(1, (static_cast<int>(m_explLines.size()) + 1) / 2);
    const char* upPath = (m_explPage > 0) ? "icons/public/ClickUp.png" : "icons/public/ClickUp_Disable.png";
    const char* dnPath = (m_explPage + 1 < pages) ? "icons/public/ClickDown.png" : "icons/public/ClickDown_Disable.png";
    if (SDL_Texture* up = fileTex(upPath)) {
        SDL_Rect r{230, 35, 20, 20};
        SDL_RenderCopy(m_host.renderer, up, nullptr, &r);
    }
    if (SDL_Texture* dn = fileTex(dnPath)) {
        SDL_Rect r{230, 68, 20, 20};
        SDL_RenderCopy(m_host.renderer, dn, nullptr, &r);
    }
}

void MiniGameManager::renderPianoGame() {
    SDL_Rect full{0, 0, 320, 240};
    if (SDL_Texture* bg = fileTex("icons/Musician/bg.png")) {
        SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
    }

    // Standard top buttons & word/explanation
    if (SDL_Texture* snd = fileTex(m_musicCanSound ? "icons/public/PlaySound.png" : "icons/public/PlaySound_Disable.png")) {
        SDL_Rect r{16, 13, 18, 14};
        SDL_RenderCopy(m_host.renderer, snd, nullptr, &r);
    }
    if (SDL_Texture* ex = fileTex("icons/public/Exit.png")) {
        SDL_Rect r{256, 34, 58, 27};
        SDL_RenderCopy(m_host.renderer, ex, nullptr, &r);
    }
    if (SDL_Texture* nx = fileTex("icons/public/Next.png")) {
        SDL_Rect r{256, 62, 58, 27};
        SDL_RenderCopy(m_host.renderer, nx, nullptr, &r);
    }
    renderSchoolHeaderScrollBtns();

    if (m_qIndex < static_cast<int>(m_roundWords.size())) {
        const auto& w = m_roundWords[static_cast<size_t>(m_qIndex)];
        std::string phon = !w.phoneticUtf8.empty()
                               ? w.phoneticUtf8
                               : (m_host.sysDict ? m_host.sysDict->getPhon(w.word) : std::string{});
        std::string title = phon.empty() ? w.word : (w.word + phon);
        m_host.text->drawText(m_host.renderer, title, 36, 12, 13, kDarkInk, true, 0, false);
    }
    for (int l = 0; l < 2; ++l) {
        size_t li = static_cast<size_t>(m_explPage * 2 + l);
        if (li < m_explLines.size()) {
            m_host.text->drawText(m_host.renderer, m_explLines[li], 16, 40 + l * 18, 11, kBrownInk,
                                  false, 0, false);
        }
    }

    if (!m_readyStarted) {
        int rw = 100, rh = 40;
        if (SDL_Texture* rg = fileTex("icons/public/readygo.png", &rw, &rh)) {
            SDL_Rect r{(320 - rw) / 2, 150, rw, rh};
            SDL_RenderCopy(m_host.renderer, rg, nullptr, &r);
        }
        return;
    }

    auto drawChain = [&](const std::vector<ColorCharItem>& chain) {
        for (const auto& item : chain) {
            if (item.color == 0) continue;
            SDL_Color col = kDarkInk;
            if (item.color == 1) col = SDL_Color{128, 128, 128, 255};
            else if (item.color == 2) col = kPianoInk;
            else if (item.color == 3) col = SDL_Color{0, 0, 0, 255};
            m_host.text->drawText(m_host.renderer, std::string(1, item.ch), item.x, item.y - 16, 16,
                                  col, true, 0, false);
        }
    };
    drawChain(m_musicUpperChain);
    drawChain(m_musicLowerChain);

    if (!m_musicRelCategoryUtf8.empty()) {
        int fw = 53, fh = 22;
        if (SDL_Texture* fr = fileTex("icons/Musician/frame.png", &fw, &fh)) {
            SDL_Rect r{148, 103, fw, fh};
            SDL_RenderCopy(m_host.renderer, fr, nullptr, &r);
            int tw = 0, th = 0;
            m_host.text->measureText(m_musicRelCategoryUtf8, 12, false, 0, tw, th);
            m_host.text->drawText(m_host.renderer, m_musicRelCategoryUtf8, 148 + fw / 2,
                                  103 + std::max(0, (fh - th) / 2), 12, kBrownInk, false, 0, true);
        }
    }

    int kw = 317, kh = 77;
    if (SDL_Texture* pk = fileTex("icons/Musician/pianokey.png", &kw, &kh)) {
        int py = 240 - kh;
        SDL_Rect pd{2, py, kw, kh};
        SDL_RenderCopy(m_host.renderer, pk, nullptr, &pd);

        for (int i = 0; i < 8; ++i) {
            int kx = 2 + kPianoKeyOffsets[i];
            int ky = py + 11;
            if (m_musicKeyFlash == i) {
                int w1 = 27, h1 = 64;
                if (SDL_Texture* kt = fileTex("icons/Musician/key" + std::to_string(i + 1) + ".png", &w1, &h1)) {
                    SDL_Rect kd{kx, ky, w1, h1};
                    SDL_RenderCopy(m_host.renderer, kt, nullptr, &kd);
                }
            }
            if (m_musicKeys[static_cast<size_t>(i)] != '\0') {
                m_host.text->drawText(m_host.renderer, std::string(1, m_musicKeys[static_cast<size_t>(i)]),
                                      kx + 6, ky + 36, 22, kPianoInk, true, 0, false);
            }
        }
    }
}

void MiniGameManager::renderDrumGame() {
    SDL_Rect full{0, 0, 320, 240};
    if (SDL_Texture* bg = fileTex("icons/Drum/DrumBG.png")) {
        SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
    }

    if (SDL_Texture* snd = fileTex(m_drumCanSound ? "icons/public/PlaySound.png" : "icons/public/PlaySound_Disable.png")) {
        SDL_Rect r{16, 13, 18, 14};
        SDL_RenderCopy(m_host.renderer, snd, nullptr, &r);
    }
    if (SDL_Texture* ex = fileTex("icons/public/Exit.png")) {
        SDL_Rect r{256, 34, 58, 27};
        SDL_RenderCopy(m_host.renderer, ex, nullptr, &r);
    }
    if (SDL_Texture* nx = fileTex("icons/public/Next.png")) {
        SDL_Rect r{256, 62, 58, 27};
        SDL_RenderCopy(m_host.renderer, nx, nullptr, &r);
    }
    renderSchoolHeaderScrollBtns();
    if (m_qIndex < static_cast<int>(m_roundWords.size())) {
        const auto& w = m_roundWords[static_cast<size_t>(m_qIndex)];
        std::string phon = !w.phoneticUtf8.empty()
                               ? w.phoneticUtf8
                               : (m_host.sysDict ? m_host.sysDict->getPhon(w.word) : std::string{});
        std::string title = phon.empty() ? w.word : (w.word + phon);
        m_host.text->drawText(m_host.renderer, title, 36, 12, 13, kDarkInk, true, 0, false);
    }
    for (int l = 0; l < 2; ++l) {
        size_t li = static_cast<size_t>(m_explPage * 2 + l);
        if (li < m_explLines.size()) {
            m_host.text->drawText(m_host.renderer, m_explLines[li], 16, 40 + l * 18, 11, kBrownInk,
                                  false, 0, false);
        }
    }

    // Example sentence on blackboard (48, 124, 250, 65) per DrumMainWnd::RepaintUI & ColorTextChain::Paint
    for (const auto& item : m_drumChain) {
        if (item.color == 0) continue;
        if (item.color == 6) {
            SDL_SetRenderDrawColor(m_host.renderer, 22, 120, 201, 255);
            SDL_Rect box{item.x, item.y - 16, 11, 16};
            SDL_RenderFillRect(m_host.renderer, &box);
            continue;
        }
        SDL_Color col{22, 120, 201, 255};
        if (item.color == 2) col = kPianoInk;
        else if (item.color == 3) col = SDL_Color{0, 0, 0, 255};
        m_host.text->drawText(m_host.renderer, std::string(1, item.ch), item.x, item.y - 16, 16,
                              col, true, 0, false);
    }

    if (!m_readyStarted) {
        int rw = 100, rh = 40;
        if (SDL_Texture* rg = fileTex("icons/public/readygo.png", &rw, &rh)) {
            SDL_Rect r{(320 - rw) / 2, 150, rw, rh};
            SDL_RenderCopy(m_host.renderer, rg, nullptr, &r);
        }
        return;
    }

    // Scrolling Drum notes clipped to QDrumRoll (10, 148, 300, 40) per QDrumRoll::paintRoll
    SDL_Rect clip{10, 148, 300, 40};
    SDL_RenderSetClipRect(m_host.renderer, &clip);
    for (const auto& note : m_drumNotes) {
        int iVar1 = (note.timeMs - m_drumScrollMs) / 10;
        int drawX = iVar1 + 22;
        if (drawX > 300 || drawX < -40) continue;
        int nw = 50, nh = 40;
        if (SDL_Texture* nt = fileTex("icons/Drum/" + std::to_string(note.colorIdx) + ".png", &nw, &nh)) {
            SDL_Rect r{10 + drawX, 148, nw, nh};
            SDL_RenderCopy(m_host.renderer, nt, nullptr, &r);
        }
        m_host.text->drawText(m_host.renderer, std::string(1, note.ch), 10 + iVar1 + 34, 148 + 13,
                              20, SDL_Color{0, 0, 0, 255}, false, 0, false);
    }
    SDL_RenderSetClipRect(m_host.renderer, nullptr);

    if (m_drumJudge >= 1 && m_drumJudge <= 4) {
        static constexpr const char* kJudge[4] = {
            "icons/Drum/cool.png", "icons/Drum/good.png", "icons/Drum/bad.png", "icons/Drum/miss.png"
        };
        int jw = 90, jh = 50;
        if (SDL_Texture* jt = fileTex(kJudge[m_drumJudge - 1], &jw, &jh)) {
            SDL_Rect jr{114, 180, jw, jh};
            SDL_RenderCopy(m_host.renderer, jt, nullptr, &jr);
        }
    }
}

void MiniGameManager::renderLineGame() {
    SDL_Rect full{0, 0, 320, 240};
    if (SDL_Texture* bg = fileTex("icons/line/_line.png")) {
        SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
    }

    SDL_Texture* pic = m_wordPicTex;
    int picW = m_wordPicW, picH = m_wordPicH;
    if (!pic) {
        std::string fb = "icons/line/back_pix0" + std::to_string(std::clamp(m_host.petSpecies, 1, 3)) + ".png";
        pic = fileTex(fb, &picW, &picH);
    }

    if (m_qIndex < static_cast<int>(m_roundWords.size())) {
        const auto& w = m_roundWords[static_cast<size_t>(m_qIndex)];
        if (!m_readyStarted || m_lineJudge != 0) {
            std::string phon = !w.phoneticUtf8.empty()
                                   ? w.phoneticUtf8
                                   : (m_host.sysDict ? m_host.sysDict->getPhon(w.word) : std::string{});
            std::string title = phon.empty() ? w.word : (w.word + " " + phon);
            m_host.text->drawText(m_host.renderer, title, 37, 10, 12, kBrownInk, true, 0, false);
        }

        // Left panel (13, 40, 105, 165): explanation text only (line_word_view.c:75-91)
        SDL_Rect leftClip{13, 40, 105, 165};
        SDL_RenderSetClipRect(m_host.renderer, &leftClip);
        m_host.text->drawText(m_host.renderer, w.explanationUtf8, 15, 42, 11, kBrownInk, false, 103, false);
        SDL_RenderSetClipRect(m_host.renderer, nullptr);
    }

    // Spelling board on right (148, 65, 120, 120) per game_line_view::paintRect
    if (SDL_Texture* sp = fileTex("icons/line/_spelling.png")) {
        SDL_Rect sr{148, 65, 120, 120};
        SDL_RenderCopy(m_host.renderer, sp, nullptr, &sr);
    }

    if (m_readyStarted && pic && picW > 0 && picH > 0) {
        if (m_lineJudge == 2) {
            SDL_Rect fullBoard{148, 65, 120, 120};
            SDL_RenderCopy(m_host.renderer, pic, nullptr, &fullBoard);
        } else {
            int n = std::max(1, m_lineGridN);
            for (int r = 0; r < n; ++r) {
                for (int c = 0; c < n; ++c) {
                    size_t idx = static_cast<size_t>(r * n + c);
                    if (idx < m_lineVisited.size() && m_lineVisited[idx] && idx < m_lineCells.size()) {
                        const auto& cell = m_lineCells[idx];
                        int sx0 = (c * picW) / n;
                        int sy0 = (r * picH) / n;
                        int sx1 = ((c + 1) * picW) / n;
                        int sy1 = ((r + 1) * picH) / n;
                        SDL_Rect src{sx0, sy0, std::max(1, sx1 - sx0), std::max(1, sy1 - sy0)};
                        SDL_Rect dst{cell.x, cell.y, cell.w, cell.h};
                        SDL_RenderCopy(m_host.renderer, pic, &src, &dst);
                    }
                }
            }
        }
    }

    // 4px #FFCC00 grid dividers inside (148, 65, 120, 120) per game_line_view.c:2044-2082
    {
        SDL_SetRenderDrawColor(m_host.renderer, 255, 204, 0, 255);
        int n = std::max(1, m_lineGridN);
        int cellStep = 120 / n;
        for (int k = 1; k < n; ++k) {
            SDL_Rect vbar{148 + k * cellStep - 2, 65, 4, 120};
            SDL_Rect hbar{148, 65 + k * cellStep - 2, 120, 4};
            SDL_RenderFillRect(m_host.renderer, &vbar);
            SDL_RenderFillRect(m_host.renderer, &hbar);
        }
    }

    if (!m_readyStarted) {
        int rw = 120, rh = 30;
        if (SDL_Texture* rg = fileTex("icons/public/readygo.png", &rw, &rh)) {
            SDL_Rect rr{148 + (120 - rw) / 2, 65 + 45, rw, rh};
            SDL_RenderCopy(m_host.renderer, rg, nullptr, &rr);
        }
        return;
    }

    // Draw 4px blue continuous stroke clipped to board (RGB(0, 128, 255))
    SDL_Rect boardClip{146, 63, 124, 124};
    SDL_RenderSetClipRect(m_host.renderer, &boardClip);
    constexpr SDL_Color kLineBlue{0, 128, 255, 255};
    for (const auto& seg : m_lineSegments) {
        drawThickLine(m_host.renderer, seg.x1, seg.y1, seg.x2, seg.y2, kLineBlue);
    }
    SDL_RenderSetClipRect(m_host.renderer, nullptr);

    // Draw all grid letter PNGs on top of the stroke (hidden when m_lineJudge == 2 reveals full picture)
    if (m_lineJudge != 2) {
        for (const auto& cell : m_lineCells) {
            std::string rel = lineTileRelPath(cell.ch);
            int pw = cell.w - 4, ph = cell.h - 4;
            if (SDL_Texture* lt = !rel.empty() ? fileTex(rel, &pw, &ph) : nullptr) {
                int maxDimW = std::max(8, cell.w - 4);
                int maxDimH = std::max(8, cell.h - 4);
                int dw = pw, dh = ph;
                if (dw > maxDimW || dh > maxDimH) {
                    double sx = static_cast<double>(maxDimW) / std::max(1, dw);
                    double sy = static_cast<double>(maxDimH) / std::max(1, dh);
                    double sc = std::min(sx, sy);
                    dw = std::max(6, static_cast<int>(dw * sc));
                    dh = std::max(6, static_cast<int>(dh * sc));
                }
                SDL_Rect dst{cell.x + (cell.w - dw) / 2, cell.y + (cell.h - dh) / 2, dw, dh};
                SDL_RenderCopy(m_host.renderer, lt, nullptr, &dst);
            } else {
                m_host.text->drawText(m_host.renderer, std::string(1, cell.ch),
                                      cell.x + cell.w / 2, cell.y + std::max(2, (cell.h - 18) / 2),
                                      16, kDarkInk, true, 0, true);
            }
        }
    }

    // Bottom live spelling preview at (144, 226 baseline) in 20pt bold dark red RGB(128, 0, 0)
    constexpr SDL_Color kPreviewRed{128, 0, 0, 255};
    if (!m_typedText.empty()) {
        SDL_Rect prevClip{136, 200, 178, 36};
        SDL_RenderSetClipRect(m_host.renderer, &prevClip);
        m_host.text->drawText(m_host.renderer, m_typedText, 144, 204, 20, kPreviewRed, true, 0, false);
        SDL_RenderSetClipRect(m_host.renderer, nullptr);
    }

    if (m_lineJudge == 2) {
        int jw = 24, jh = 24;
        if (SDL_Texture* jt = fileTex("icons/line/right_.png", &jw, &jh)) {
            SDL_Rect jr{270, 132, jw, jh};
            SDL_RenderCopy(m_host.renderer, jt, nullptr, &jr);
        }
    } else if (m_lineJudge == 4) {
        int jw = 24, jh = 24;
        if (SDL_Texture* jt = fileTex("icons/line/error_.png", &jw, &jh)) {
            SDL_Rect jr{272, 134, jw, jh};
            SDL_RenderCopy(m_host.renderer, jt, nullptr, &jr);
        }
    }
}

void MiniGameManager::renderEraserGame() {
    SDL_Rect full{0, 0, 320, 240};
    if (SDL_Texture* bg = fileTex("icons/eraser/backdrop.png")) {
        SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
    }
    if (SDL_Texture* snd = fileTex("icons/public/PlaySound.png")) {
        SDL_Rect r{16, 13, 18, 14};
        SDL_RenderCopy(m_host.renderer, snd, nullptr, &r);
    }
    if (SDL_Texture* ex = fileTex("icons/public/Exit.png")) {
        SDL_Rect r{256, 34, 58, 27};
        SDL_RenderCopy(m_host.renderer, ex, nullptr, &r);
    }
    if (SDL_Texture* nx = fileTex("icons/public/Next.png")) {
        SDL_Rect r{256, 62, 58, 27};
        SDL_RenderCopy(m_host.renderer, nx, nullptr, &r);
    }
    renderSchoolHeaderScrollBtns();

    if (m_qIndex < static_cast<int>(m_roundWords.size()) && (!m_readyStarted || m_eraserJudgePhase == 2)) {
        const auto& w = m_roundWords[static_cast<size_t>(m_qIndex)];
        std::string phon = !w.phoneticUtf8.empty()
                               ? w.phoneticUtf8
                               : (m_host.sysDict ? m_host.sysDict->getPhon(w.word) : std::string{});
        std::string title = phon.empty() ? w.word : (w.word + " " + phon);
        m_host.text->drawText(m_host.renderer, title, 36, 10, 12, kBrownInk, true, 0, false);
    }

    for (int l = 0; l < 2; ++l) {
        size_t li = static_cast<size_t>(m_explPage * 2 + l);
        if (li < m_explLines.size()) {
            m_host.text->drawText(m_host.renderer, m_explLines[li], 16, 40 + l * 18, 11, kBrownInk,
                                  false, 0, false);
        }
    }

    if (!m_readyStarted) {
        int rw = 120, rh = 30;
        if (SDL_Texture* rg = fileTex("icons/public/readygo.png", &rw, &rh)) {
            SDL_Rect r{(320 - rw) / 2, 155, rw, rh};
            SDL_RenderCopy(m_host.renderer, rg, nullptr, &r);
        }
        return;
    }

    // 1:1 with eraser_bas_view::paintEvent (widget y=110, letters at local y=45 -> screen y=155)
    int curX = getEraserStartX();
    for (int i = 0; i < static_cast<int>(m_eraserTiles.size()); ++i) {
        char c = m_eraserTiles[static_cast<size_t>(i)];
        int tw = 18, th = 34;
        std::string rel = eraserTileRelPath(c);
        if (SDL_Texture* tt = !rel.empty() ? fileTex(rel, &tw, &th) : nullptr) {
            SDL_Rect td{curX, 155, tw, th};
            SDL_RenderCopy(m_host.renderer, tt, nullptr, &td);
        } else {
            m_host.text->drawText(m_host.renderer, std::string(1, c), curX, 155, 22, kDarkInk,
                                  true, 0, false);
        }
        if (i == m_eraserSelectedIdx) {
            SDL_Rect tileBox{curX, 155, tw, th};
            SDL_SetRenderDrawColor(m_host.renderer, 255, 255, 255, 255);
            for (const SDL_Rect& sr : m_eraserSmearRects) {
                SDL_Rect clipped{};
                if (SDL_IntersectRect(&sr, &tileBox, &clipped)) {
                    SDL_RenderFillRect(m_host.renderer, &clipped);
                }
            }
        }
        curX += tw;
    }

    if (m_eraserDragging) {
        int ew = 22, eh = 22;
        if (SDL_Texture* er = fileTex("icons/eraser/_eraser.png", &ew, &eh)) {
            SDL_Rect r{m_eraserPosX, m_eraserPosY, ew, eh};
            SDL_RenderCopy(m_host.renderer, er, nullptr, &r);
        }
    }

    if (m_eraserJudgePhase == 2) {
        const char* judgeRel = m_eraserJudgeRight ? "icons/public/right.png" : "icons/public/error.png";
        int jw = 24, jh = 24;
        if (SDL_Texture* jt = fileTex(judgeRel, &jw, &jh)) {
            int jx = std::min(m_eraserJudgeRight ? (curX + 15) : (curX + 17), 320 - jw - 2);
            SDL_Rect jr{jx, m_eraserJudgeRight ? 155 : 157, jw, jh};
            SDL_RenderCopy(m_host.renderer, jt, nullptr, &jr);
        }
    }
}

void MiniGameManager::renderBasketGame() {
    SDL_Rect full{0, 0, 320, 240};
    if (SDL_Texture* bg = fileTex("icons/basket/baseball_back.png")) {
        SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
    }

    if (SDL_Texture* snd = fileTex("icons/public/PlaySound.png")) {
        SDL_Rect r{15, 12, 18, 14};
        SDL_RenderCopy(m_host.renderer, snd, nullptr, &r);
    }
    if (SDL_Texture* ex = fileTex("icons/public/Exit.png")) {
        SDL_Rect r{255, 35, 58, 27};
        SDL_RenderCopy(m_host.renderer, ex, nullptr, &r);
    }
    if (SDL_Texture* nx = fileTex("icons/public/Next.png")) {
        SDL_Rect r{255, 64, 58, 27};
        SDL_RenderCopy(m_host.renderer, nx, nullptr, &r);
    }
    renderSchoolHeaderScrollBtns();

    if (m_qIndex < static_cast<int>(m_roundWords.size()) &&
        (!m_readyStarted || m_basketState == 20 || m_basketState == 14 || m_basketState == 15)) {
        const auto& w = m_roundWords[static_cast<size_t>(m_qIndex)];
        std::string phon = !w.phoneticUtf8.empty()
                               ? w.phoneticUtf8
                               : (m_host.sysDict ? m_host.sysDict->getPhon(w.word) : std::string{});
        std::string title = phon.empty() ? w.word : (w.word + " " + phon);
        m_host.text->drawText(m_host.renderer, title, 45, 12, 12, kBrownInk, true, 0, false);
    }

    for (int l = 0; l < 2; ++l) {
        size_t li = static_cast<size_t>(m_explPage * 2 + l);
        if (li < m_explLines.size()) {
            m_host.text->drawText(m_host.renderer, m_explLines[li], 16, 38 + l * 18, 11, kBrownInk,
                                  false, 0, false);
        }
    }

    if (m_basketState == 20 || !m_readyStarted) {
        int sw = 26, sh = 102;
        if (SDL_Texture* sr = fileTex("icons/basket/selectrect.png", &sw, &sh)) {
            SDL_Rect sd{281, 124, sw, sh};
            SDL_RenderCopy(m_host.renderer, sr, nullptr, &sd);
        }
        int bw = 34, bh = 34;
        if (SDL_Texture* ball = fileTex("icons/basket/basketball.png", &bw, &bh)) {
            SDL_Rect bd{120, 200, bw, bh};
            SDL_RenderCopy(m_host.renderer, ball, nullptr, &bd);
        }
        int hw = 102, hh = 31;
        if (SDL_Texture* hl = fileTex("icons/basket/handleft.png", &hw, &hh)) {
            SDL_Rect hd{91, 203, hw, hh};
            SDL_RenderCopy(m_host.renderer, hl, nullptr, &hd);
        }
        int rw = 120, rh = 31;
        if (SDL_Texture* rg = fileTex("icons/public/readygo.png", &rw, &rh)) {
            SDL_Rect rd{85, 140, rw, rh};
            SDL_RenderCopy(m_host.renderer, rg, nullptr, &rd);
        }
        return;
    }

    // Power bar move.png drawn FIRST (bottom-anchored at y=227), then selectrect.png ON TOP, then letters ON TOP
    int mw = 23, mh = 103;
    if (SDL_Texture* mv = fileTex("icons/basket/move.png", &mw, &mh)) {
        int barH = std::clamp(227 - m_basketMoveY, 0, mh);
        if (barH > 0) {
            SDL_Rect src{0, 0, mw, barH};
            SDL_Rect md{281, m_basketMoveY, mw, barH};
            SDL_RenderCopy(m_host.renderer, mv, &src, &md);
        }
    }
    int sw = 26, sh = 102;
    if (SDL_Texture* sr = fileTex("icons/basket/selectrect.png", &sw, &sh)) {
        SDL_Rect sd{281, 124, sw, sh};
        SDL_RenderCopy(m_host.renderer, sr, nullptr, &sd);
    }

    // Basketball hoop at (103, 110) per BasketGameWindow.c
    int gw = 48, gh = 48;
    SDL_Texture* gate = fileTex("icons/basket/ball_gate.png", &gw, &gh);
    if (gate) {
        SDL_Rect gd{103, 110, gw, gh};
        SDL_RenderCopy(m_host.renderer, gate, nullptr, &gd);
    }

    int bw = 34, bh = 34;
    if (SDL_Texture* ball = fileTex("icons/basket/basketball.png", &bw, &bh)) {
        SDL_Rect bd{m_basketBallX, m_basketBallY, bw, bh};
        SDL_RenderCopy(m_host.renderer, ball, nullptr, &bd);
    }
    if (((m_basketState == 1 && m_basketShotRight && !m_basketBallRising) || m_basketState == 14) && gate) {
        SDL_Rect gd{103, 110, gw, gh};
        SDL_RenderCopy(m_host.renderer, gate, nullptr, &gd);
    }

    if (m_basketState == 1 || m_basketState == 14) {
        int hw = 114, hh = 45;
        if (SDL_Texture* hr = fileTex("icons/basket/handright.png", &hw, &hh)) {
            SDL_Rect hd{91, 200, hw, hh};
            SDL_RenderCopy(m_host.renderer, hr, nullptr, &hd);
        }
    } else {
        int hw = 102, hh = 31;
        if (SDL_Texture* hl = fileTex("icons/basket/handleft.png", &hw, &hh)) {
            SDL_Rect hd{91, 203, hw, hh};
            SDL_RenderCopy(m_host.renderer, hl, nullptr, &hd);
        }
    }

    // 4 candidate letters inside selectrect (x=283, y=124 + i*25) in blue RGB(22, 120, 201)
    constexpr SDL_Color kBasketBlue{22, 120, 201, 255};
    constexpr SDL_Color kBasketRed{255, 0, 0, 255};
    for (int i = 0; i < 4; ++i) {
        m_host.text->drawText(m_host.renderer, std::string(1, m_basketChoices[static_cast<size_t>(i)]),
                              283 + 12, 124 + i * 25 + 1, 20, kBasketBlue, true, 0, true);
    }

    // Word display at baseline 190 (top y=166) with 19px step (BasketGameWindow.c:1055-1293)
    int len = static_cast<int>(m_sportsWord.size());
    int startX = (len < 6) ? 110 : (len < 11 ? 70 : (len < 13 ? 30 : 10));
    int activePos = (m_basketBlankCursor >= 0 &&
                     m_basketBlankCursor < static_cast<int>(m_basketBlankPositions.size()))
                        ? m_basketBlankPositions[static_cast<size_t>(m_basketBlankCursor)]
                        : -1;
    for (int i = 0; i < len; ++i) {
        bool isBlank = false;
        if (m_basketState != 14 && m_basketState != 15) {
            for (int b = m_basketBlankCursor; b < static_cast<int>(m_basketBlankPositions.size()); ++b) {
                if (m_basketBlankPositions[static_cast<size_t>(b)] == i) {
                    isBlank = true;
                    break;
                }
            }
        }
        int x = startX + i * 19;
        if (isBlank) {
            SDL_Color ink = (i == activePos && m_basketBlinkTick < 4) ? kBasketRed : kBasketBlue;
            m_host.text->drawText(m_host.renderer, "?", x, 166, 20, ink, true, 0, false);
            m_host.text->drawText(m_host.renderer, "_", x, 166, 20, ink, true, 0, false);
        } else {
            m_host.text->drawText(m_host.renderer, std::string(1, m_sportsWord[static_cast<size_t>(i)]),
                                  x, 166, 20, kBasketBlue, true, 0, false);
        }
    }

    if (m_basketState == 14) {
        int jw = 24, jh = 24;
        if (SDL_Texture* jt = fileTex("icons/public/right.png", &jw, &jh)) {
            SDL_Rect jd{210, 185, jw, jh};
            SDL_RenderCopy(m_host.renderer, jt, nullptr, &jd);
        }
    } else if (m_basketState == 15) {
        int jw = 24, jh = 24;
        if (SDL_Texture* jt = fileTex("icons/public/error.png", &jw, &jh)) {
            SDL_Rect jd{210, 191, jw, jh};
            SDL_RenderCopy(m_host.renderer, jt, nullptr, &jd);
        }
    }
}

void MiniGameManager::renderBaseballGame() {
    SDL_Rect full{0, 0, 320, 240};
    if (SDL_Texture* bg = fileTex("icons/baseball/baseball_back.png")) {
        SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
    }

    if (SDL_Texture* snd = fileTex("icons/public/PlaySound.png")) {
        SDL_Rect r{15, 12, 18, 14};
        SDL_RenderCopy(m_host.renderer, snd, nullptr, &r);
    }
    if (SDL_Texture* ex = fileTex("icons/public/Exit.png")) {
        SDL_Rect r{255, 35, 58, 27};
        SDL_RenderCopy(m_host.renderer, ex, nullptr, &r);
    }
    if (SDL_Texture* nx = fileTex("icons/public/Next.png")) {
        SDL_Rect r{255, 64, 58, 27};
        SDL_RenderCopy(m_host.renderer, nx, nullptr, &r);
    }
    renderSchoolHeaderScrollBtns();

    if (m_qIndex < static_cast<int>(m_roundWords.size()) &&
        (!m_readyStarted || m_baseState == 0 || m_baseState == 7 || m_baseState == 9)) {
        const auto& w = m_roundWords[static_cast<size_t>(m_qIndex)];
        std::string phon = !w.phoneticUtf8.empty()
                               ? w.phoneticUtf8
                               : (m_host.sysDict ? m_host.sysDict->getPhon(w.word) : std::string{});
        std::string title = phon.empty() ? w.word : (w.word + " " + phon);
        m_host.text->drawText(m_host.renderer, title, 45, 12, 12, kBrownInk, true, 0, false);
    }

    for (int l = 0; l < 2; ++l) {
        size_t li = static_cast<size_t>(m_explPage * 2 + l);
        if (li < m_explLines.size()) {
            m_host.text->drawText(m_host.renderer, m_explLines[li], 16, 38 + l * 18, 11, kBrownInk,
                                  false, 0, false);
        }
    }

    // Bat at (180, 193) per BaseGameWindow.c:1469
    int bw = 50, bh = 36;
    const char* batRel = (m_baseState == 3 || m_baseState == 7 || m_baseState == 9)
                             ? "icons/baseball/ballwithbang1.png"
                             : "icons/baseball/ballwithbang.png";
    if (SDL_Texture* bat = fileTex(batRel, &bw, &bh)) {
        SDL_Rect bd{180, 193, bw, bh};
        SDL_RenderCopy(m_host.renderer, bat, nullptr, &bd);
    }

    if (m_baseState == 0 || !m_readyStarted) {
        int mw = 24, mh = 24;
        if (SDL_Texture* ball = fileTex("icons/baseball/baseballbig.png", &mw, &mh)) {
            SDL_Rect bd{137, 180, mw, mh};
            SDL_RenderCopy(m_host.renderer, ball, nullptr, &bd);
        }
        int rw = 120, rh = 31;
        if (SDL_Texture* rg = fileTex("icons/public/readygo.png", &rw, &rh)) {
            SDL_Rect rd{85, 140, rw, rh};
            SDL_RenderCopy(m_host.renderer, rg, nullptr, &rd);
        }
        return;
    }

    // Remaining letters at x = i * 32 + 27, baseline y = 135 (top 113) in RGB(1, 55, 150)
    constexpr SDL_Color kBaseWordBlue{1, 55, 150, 255};
    int dispLen = static_cast<int>(m_baseDisplay.size());
    for (int i = 0; i < dispLen; ++i) {
        m_host.text->drawText(m_host.renderer, std::string(1, m_baseDisplay[static_cast<size_t>(i)]),
                              i * 32 + 27, 113, 22, kBaseWordBlue, true, 0, false);
    }

    if (m_baseState == 1) {
        int mw = 24, mh = 24;
        if (SDL_Texture* ball = fileTex("icons/baseball/baseballbig.png", &mw, &mh)) {
            SDL_Rect bd{137, 180, mw, mh};
            SDL_RenderCopy(m_host.renderer, ball, nullptr, &bd);
        }
        for (int k = 0; k < static_cast<int>(m_baseCutChunk.size()); ++k) {
            m_host.text->drawText(m_host.renderer, std::string(1, m_baseCutChunk[static_cast<size_t>(k)]),
                                  142 + k * 16, 190, 22, kBaseWordBlue, true, 0, false);
        }
        if (m_baseAimLane >= 0 && m_baseAimLane <= 9) {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "icons/baseball/%02d.png", m_baseAimLane + 1);
            int aw = 24, ah = 36;
            if (SDL_Texture* arr = fileTex(buf, &aw, &ah)) {
                SDL_Rect ar{kBaseStayX[m_baseAimLane], 140, aw, ah};
                SDL_RenderCopy(m_host.renderer, arr, nullptr, &ar);
            }
        }
    } else if (m_baseState == 3) {
        const char* ballRel = "icons/baseball/baseballbig3.png";
        if (m_baseBallY >= 170) ballRel = "icons/baseball/baseballbig.png";
        else if (m_baseBallY >= 160) ballRel = "icons/baseball/baseballbig1.png";
        else if (m_baseBallY >= 150) ballRel = "icons/baseball/baseballbig2.png";
        int mw = 24, mh = 24;
        if (SDL_Texture* ball = fileTex(ballRel, &mw, &mh)) {
            SDL_Rect bd{m_baseBallX, m_baseBallY, mw, mh};
            SDL_RenderCopy(m_host.renderer, ball, nullptr, &bd);
        }
        for (int k = 0; k < static_cast<int>(m_baseCutChunk.size()); ++k) {
            m_host.text->drawText(m_host.renderer, std::string(1, m_baseCutChunk[static_cast<size_t>(k)]),
                                  m_baseTextX + k * 16 + 5, m_baseTextY - 20, 22,
                                  kBaseWordBlue, true, 0, false);
        }
    } else if (m_baseState == 7 || m_baseState == 9) {
        int mw = 24, mh = 24;
        if (SDL_Texture* ball = fileTex("icons/baseball/baseballbig3.png", &mw, &mh)) {
            SDL_Rect bd{m_baseBallX, m_baseBallY, mw, mh};
            SDL_RenderCopy(m_host.renderer, ball, nullptr, &bd);
        }
        for (int k = 0; k < static_cast<int>(m_baseCutChunk.size()); ++k) {
            m_host.text->drawText(m_host.renderer, std::string(1, m_baseCutChunk[static_cast<size_t>(k)]),
                                  m_baseTextX + k * 16 + 5, m_baseTextY - 20, 22,
                                  kBaseWordBlue, true, 0, false);
        }
        SDL_Color previewCol = (m_baseState == 7) ? SDL_Color{255, 100, 0, 255} : SDL_Color{70, 70, 70, 255};
        std::string shownWord = m_sportsWord;
        if (m_baseState == 9) {
            int ins = std::clamp(m_baseFlightLane, 0, static_cast<int>(m_baseDisplay.size()));
            shownWord = m_baseDisplay.substr(0, static_cast<size_t>(ins)) + m_baseCutChunk +
                        m_baseDisplay.substr(static_cast<size_t>(ins));
        }
        int fullLen = static_cast<int>(shownWord.size());
        for (int i = 0; i < fullLen; ++i) {
            m_host.text->drawText(m_host.renderer, std::string(1, shownWord[static_cast<size_t>(i)]),
                                  50 + i * 20, 165, 20, previewCol, true, 0, false);
        }
        if (m_baseResultTick >= 20) {
            const char* judgeRel = (m_baseState == 7) ? "icons/public/right.png" : "icons/public/error.png";
            int jw = 24, jh = 24;
            if (SDL_Texture* jt = fileTex(judgeRel, &jw, &jh)) {
                SDL_Rect jd{140, (m_baseState == 7) ? 187 : 185, jw, jh};
                SDL_RenderCopy(m_host.renderer, jt, nullptr, &jd);
            }
        }
    }
}

void MiniGameManager::renderResult() {
    SDL_Rect full{0, 0, 320, 240};

    if (isArenaVenue(m_venue)) {
        // Exact WordQueueContestRecordWnd::WordQueueContestRecordWnd layout (WordQueueContestRecordWnd.c:334-396)
        SDL_SetRenderDrawColor(m_host.renderer, 255, 248, 210, 255);
        SDL_RenderFillRect(m_host.renderer, &full);

        int portraitStage = std::clamp((m_host.petLevel - 1) / 5 + 1, 1, 6);
        std::string portRel = "icons/portrait/pet" + std::to_string(std::clamp(m_host.petSpecies, 1, 3)) +
                              "_level_" + std::to_string(portraitStage) + ".png";
        int pw = 80, ph = 80;
        if (SDL_Texture* port = fileTex(portRel, &pw, &ph)) {
            SDL_Rect pr{(320 - pw) / 2, 110 - (ph * 3) / 4, pw, ph};
            SDL_RenderCopy(m_host.renderer, port, nullptr, &pr);
        }

        if (SDL_Texture* bg = nsrTex(0x0F)) {
            SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
        }

        m_host.text->drawText(m_host.renderer, m_host.petNameUtf8, 157, 117, 12, kDarkInk, true, 96, true);

        int scoreTier = calBestScoreForTest(m_correctCount, m_totalQuestions);
        uint32_t ribbonId = static_cast<uint32_t>(5 + scoreTier); // 1->0x06 .. 5->0x0A
        int rw = 62, rh = 62;
        if (SDL_Texture* rib = nsrTex(ribbonId, &rw, &rh)) {
            SDL_Rect rr{4, 139, rw, rh};
            SDL_RenderCopy(m_host.renderer, rib, nullptr, &rr);
        }

        int pct = (m_totalQuestions > 0) ? ((m_correctCount * 100) / m_totalQuestions) : 0;
        m_host.text->drawText(m_host.renderer, std::to_string(m_totalQuestions), 127, 164, 12, kDarkInk,
                              true, 0, true);
        m_host.text->drawText(m_host.renderer, std::to_string(m_correctCount), 252, 164, 12, kDarkInk,
                              true, 0, true);
        m_host.text->drawText(m_host.renderer, std::to_string(m_lastGoldEarned), 135, 185, 12, kDarkInk,
                              true, 0, true);
        m_host.text->drawText(m_host.renderer, std::to_string(m_lastPotentialEarned), 252, 185, 12,
                              kDarkInk, true, 0, true);
        m_host.text->drawText(m_host.renderer, std::to_string(pct) + "%", 132, 206, 12, kDarkInk,
                              true, 0, true);
        return;
    }

    // WordQueueSchoolRecordWnd (WordQueueSchoolRecordWnd.c:108-237, 412-538)
    uint32_t bgId = 0x8C;
    if (m_venue == VenueKind::CultureGame) bgId = 0x95;
    else if (m_venue == VenueKind::SportsGame) bgId = 0x98;
    if (SDL_Texture* bg = nsrTex(bgId)) {
        SDL_RenderCopy(m_host.renderer, bg, nullptr, &full);
    }

    int wrongCnt = 0, passCnt = 0, skipCnt = 0;
    auto rows = buildSchoolResultRows(m_resultTab, wrongCnt, passCnt, skipCnt);
    const int vals[5] = {wrongCnt, passCnt, skipCnt, m_lastGoldEarned, m_lastExpEarned};
    static constexpr int kTabYs[5] = {60, 93, 127, 160, 193};
    static constexpr int kNumYs[5] = {65, 97, 131, 164, 197};
    static constexpr uint32_t kTabIds[5][2] = {
        {0x8F, 0x90}, {0x8D, 0x8E}, {0x96, 0x97}, {0x93, 0x94}, {0x91, 0x92}
    };
    for (int t = 0; t < 5; ++t) {
        uint32_t tid = kTabIds[t][(m_resultTab == t) ? 1 : 0];
        if (SDL_Texture* ttex = nsrTex(tid)) {
            SDL_Rect tr{15, kTabYs[t], 94, 27};
            SDL_RenderCopy(m_host.renderer, ttex, nullptr, &tr);
        }
        m_host.text->drawText(m_host.renderer, std::to_string(vals[t]), 134, kNumYs[t] + 3, 12,
                              kBrownInk, true, 0, true);
    }

    int maxS = std::max(0, static_cast<int>(rows.size()) - 8);
    m_resultScroll = std::clamp(m_resultScroll, 0, maxS);
    const bool twoCol = (m_resultTab >= 3);
    const int wordMaxPx = twoCol ? 98 : 116;
    for (int r = 0; r < 8; ++r) {
        size_t idx = static_cast<size_t>(m_resultScroll + r);
        if (idx >= rows.size()) break;
        int ry = 52 + r * 22;
        m_host.text->drawText(m_host.renderer, fitTextWidth(m_host.text, rows[idx].first, wordMaxPx, 11),
                              168, ry + 5, 11, kListInk, false, 0, false);
        if (twoCol) {
            m_host.text->drawText(m_host.renderer, rows[idx].second, 278, ry + 5, 11, kListInk,
                                  false, 0, true);
        }
    }

    if (SDL_Texture* slider = nsrTex(0x10)) {
        int sy = 73 + ((maxS > 0) ? (m_resultScroll * (209 - 73 - 24)) / maxS : 0);
        SDL_Rect sr{289, sy, 20, 24};
        SDL_RenderCopy(m_host.renderer, slider, nullptr, &sr);
    }
}

} // namespace pe
