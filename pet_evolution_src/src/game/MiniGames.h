#pragma once

#include "formats/CwjlDict.h"
#include "formats/NfbiPack.h"
#include "formats/SysDict.h"
#include "ui/HelpPopup.h"
#include "ui/TextRenderer.h"

#include <SDL.h>
#include <array>
#include <cstdint>
#include <ctime>
#include <functional>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

namespace pe {

// Mirrors IdTimeInfo in LsrFile.c (12 bytes per word)
struct LsrWordState {
    uint16_t year = 0;          // IdTimeInfo[0..1]
    uint8_t month = 0;          // IdTimeInfo[2]
    uint8_t day = 0;            // IdTimeInfo[3]
    int32_t secOfDay = 0;       // IdTimeInfo[4..7] = hour*3600 + min*60 + sec
    uint8_t practiceNum = 0;    // IdTimeInfo[8], 0..5
    uint8_t reviewStage = 0;    // IdTimeInfo[9], 0..4
    int8_t potentialPoints = 1; // IdTimeInfo[10], initialized to 1 (LsrFile.c:568)
};

inline int lsrCalIdGold(const CwjlLesson& lesson, const LsrWordState& info) {
    return (info.practiceNum < 5)
               ? static_cast<int>(lesson.rewardTable[info.practiceNum])
               : static_cast<int>(lesson.rewardTable[0]);
}

inline int lsrCalIdExp(const CwjlLesson& lesson, const LsrWordState& info, bool reviewMode) {
    if (info.practiceNum == 0 || reviewMode) {
        return (info.practiceNum < 5)
                   ? static_cast<int>(lesson.rewardTable[info.practiceNum])
                   : static_cast<int>(lesson.rewardTable[0]);
    }
    return 0;
}

inline int lsrTakePotentialPoint(LsrWordState& info) {
    if (info.potentialPoints < 1) return 0;
    int pts = info.potentialPoints;
    info.potentialPoints = static_cast<int8_t>(pts - 1);
    return pts;
}

inline void lsrIncPracticeNum(LsrWordState& info, bool reviewMode) {
    if (info.practiceNum == 0) {
        std::time_t now = std::time(nullptr);
        std::tm localTm{};
#ifdef _WIN32
        localtime_s(&localTm, &now);
#else
        localtime_r(&now, &localTm);
#endif
        info.year = static_cast<uint16_t>(localTm.tm_year + 1900);
        info.month = static_cast<uint8_t>(localTm.tm_mon + 1);
        info.day = static_cast<uint8_t>(localTm.tm_mday);
        info.secOfDay = localTm.tm_hour * 3600 + localTm.tm_min * 60 + localTm.tm_sec;
    }
    if (info.practiceNum < 5) ++info.practiceNum;
    if (reviewMode && info.reviewStage < 4) ++info.reviewStage;
}

enum class VenueKind {
    ShotGame = 3,     // 射击场 (Arena 0)
    SwimGame = 4,     // 游泳馆 (Arena 1)
    BalanceGame = 5,  // 体操馆 (Arena 2)
    HornorRoom = 6,   // 荣誉堂
    MusicGame = 7,    // 艺术课 (School 3: Piano / Drum)
    CultureGame = 8,  // 文化课 (School 4: Line / Eraser)
    SportsGame = 9    // 体育课 (School 5: Basket / Baseball)
};

enum class MiniGameStage {
    ReviewSelectPnum,    // ReviewSelectPnumWnd (School Ebbinghaus review stages)
    ReviewSelectLesson,  // ReviewSelectLessonWnd
    SelectGrade,         // StudySelectGradeWnd (School step 1)
    SelectLesson,        // ContestSelectLessonWnd (Arena) / StudySelectLessonWnd (School step 2)
    EditWords,           // StudyEditWordWnd (School Col-2 word skip editor)
    Playing,             // Active venue game (+ ReadyGo / ExciseResult)
    Result               // WordQueueContestRecordWnd / WordQueueSchoolRecordWnd
};

enum class SchoolSubMode {
    Piano = 0,
    Drum = 1,
    Line = 2,
    Eraser = 3,
    Basket = 4,
    Baseball = 5
};

struct MiniGameHost {
    SDL_Renderer* renderer = nullptr;
    TextRenderer* text = nullptr;
    const CwjlDict* dict = nullptr;
    const SysDict* sysDict = nullptr;
    const NfbiPack* nsrPack = nullptr;
    std::unordered_map<uint32_t, LsrWordState>* lsrWordStates = nullptr;
    std::function<SDL_Texture*(const std::string& relPath, int* w, int* h)> loadFileTex;
    std::function<SDL_Texture*(const std::string& key, const std::vector<uint8_t>& bytes, int* w, int* h)> loadMemTex;
    std::function<std::vector<uint8_t>(const std::string& relPath)> loadFileBytes;
    std::function<void(int goldDelta, int expDelta, int potentialDelta,
                       int contestWordsDelta, int schoolWordsDelta, int wordsLearned)> onReward;
    std::function<void(const std::string& bgmPath)> onPlayMusic;
    std::function<void(const std::string& relSfxPath)> onPlaySfx;
    std::function<void(const std::string& word)> onPlayWordSound;
    std::function<void()> onStopWordSound;
    std::function<void(const std::string& relPath)> onPlayGameSound;
    std::function<void()> onStopGameSound;
    std::function<bool()> isGameSoundIdle;
    std::function<void()> onExit;
    std::function<void()> onOpenSelectLib;
    std::string helpTxtPath;
    int petSpecies = 1;
    int petLevel = 1;
    std::string petNameUtf8 = "诺亚";
    int honorCups = 0;
    int honorMedals = 0;
    int totalWordsLearned = 0;
};

class MiniGameManager {
public:
    struct TimeInfoEntry {
        int timeMs = 0;
        int value = 1;
    };

    struct ColorCharItem {
        char ch = ' ';
        int x = 0;
        int y = 0;     // Qt baseline Y (draw at y - 16 in SDL top-left coords)
        int color = 0; // 0=hidden, 1=darkGray, 2=magenta(236,0,140), 3=black, 4=purple, 5=blue(22,120,201), 6=blankBox
    };

    ~MiniGameManager();

    bool openVenue(int functionId, MiniGameHost host);
    void close();
    void clearCachedTextures();

    void handleKeyDown(SDL_Keycode key);
    void handleMouseMove(int lx, int ly);
    void handleMouseDown(int lx, int ly);
    void handleMouseUp(int lx, int ly);
    void handleMouseWheel(int deltaY, int lx);
    void update(double dt);
    void render();

    // Runtime inspection & smoke-test helpers
    bool startSelectedLessonForTest();
    bool submitTestAnswer();
    MiniGameStage stage() const { return m_stage; }
    VenueKind venue() const { return m_venue; }
    SchoolSubMode schoolSubMode() const { return m_schoolSub; }
    int currentQuestionIndex() const { return m_qIndex; }
    int totalQuestions() const { return m_totalQuestions; }
    int correctCount() const { return m_correctCount; }
    int score() const { return m_score; }
    int lastGoldEarned() const { return m_lastGoldEarned; }
    int lastExpEarned() const { return m_lastExpEarned; }
    int lastPotentialEarned() const { return m_lastPotentialEarned; }
    bool inExciseResult() const { return m_inExciseResult; }
    bool exciseShowCard() const { return m_exciseShowCard; }
    const std::string& currentTargetAlpha() const { return m_targetAlpha; }
    const std::array<std::string, 3>& shotOptions() const { return m_options; }
    int shotState() const { return m_shotState; }
    int shotOptFontSize() const { return m_shotOptFontSize; }
    int swimState() const { return m_swimState; }
    const std::string& swimDisplayExample() const { return m_swimDisplayExample; }
    const std::array<char, 8>& swimButtons() const { return m_swimButtons; }
    const std::string& swimTargetWord() const { return m_swimTargetWord; }
    int balanceState() const { return m_balanceState; }
    int balanceBgBaseScrollX() const { return m_balanceBgBaseScrollX; }
    const std::string& balanceTargetWord() const { return m_balanceTargetWord; }
    const std::string& balanceTiles() const { return m_balanceTiles; }
    static std::string balanceTilePathForTest(char ch);
    void forceSchoolSubModeForTest(SchoolSubMode mode);
    const std::vector<TimeInfoEntry>& musicTimeInfo() const { return m_musicTimeInfo; }
    size_t musicUpperChainCount() const { return m_musicUpperChain.size(); }
    const std::string& musicRelCategoryUtf8() const { return m_musicRelCategoryUtf8; }
    const std::string& musicRelWord() const { return m_musicRelWord; }
    const std::array<char, 8>& musicKeys() const { return m_musicKeys; }
    int musicReplayMode() const { return m_musicReplayMode; }
    int musicCursor() const { return m_musicCursor; }
    const std::string& drumExample() const { return m_drumExample; }
    int drumBlankCount() const;
    size_t drumNoteCount() const { return m_drumNotes.size(); }
    int drumLastJudge() const { return m_drumJudge; }
    void triggerExcisePopupForTest(bool wasCorrect);
    void openWordCardFromExciseForTest();
    void closeWordCardFromExciseForTest();

    // #22 ~ #27 test accessors
    int lineGridN() const { return m_lineGridN; }
    size_t lineCellCount() const { return m_lineCells.size(); }
    int lineJudge() const { return m_lineJudge; }
    bool isLineSnakeValidForTest() const;
    const std::string& eraserTargetWord() const { return m_eraserTargetWord; }
    const std::string& eraserTiles() const { return m_eraserTiles; }
    int eraserJudgePhase() const { return m_eraserJudgePhase; }
    static std::string eraserTilePathForTest(char ch);
    int basketState() const { return m_basketState; }
    size_t basketBlankCount() const { return m_basketBlankPositions.size(); }
    int basketBlankCursor() const { return m_basketBlankCursor; }
    int basketCorrectChoice() const { return m_basketCorrectChoice; }
    int basketMoveY() const { return m_basketMoveY; }
    static int basketMoveStopPositionForTest(int moveY);
    int baseState() const { return m_baseState; }
    const std::string& baseCutChunk() const { return m_baseCutChunk; }
    int baseCutGap() const { return m_baseCutGap; }
    int baseAimLane() const { return m_baseAimLane; }
    static int baseAimLaneForTest(int mx, int my);

    // #28 ~ #30 test accessors
    static int calBestScoreForTest(int rightCnt, int totalCnt);
    int resultTab() const { return m_resultTab; }
    int resultScroll() const { return m_resultScroll; }
    bool inHelp() const { return m_helpPopup.isOpen(); }
    std::string currentHelpTextForTest() const;
    int honorPage() const { return m_honorPage; }
    int honorDetailIsCup() const { return m_honorDetailIsCup; }
    int honorDetailIdx() const { return m_honorDetailIdx; }

    // #47 / #48 helpers & test accessors
    void onTextbookChanged();
    bool isReviewMode() const { return m_reviewMode; }
    int reviewTotalDueCount() const { return m_reviewReport.totalCount(); }
    int editSkippedCount() const;
    size_t skipWordsCount() const { return m_skipWords.size(); }

private:
    struct LessonReviewEntry {
        int gradeIdx = 0;
        int lessonIdx = 0;
        std::string lessonNameUtf8;
        std::vector<uint32_t> dueWordIds;
    };

    struct ReviewReportData {
        std::array<std::vector<LessonReviewEntry>, 4> stages;
        int stageWordCount(int s) const;
        int totalCount() const;
    };

    struct FlatLessonEntry {
        int gradeIdx = 0;
        int lessonIdx = 0;
        std::string labelUtf8;
        uint32_t wordCount = 0;
    };

    struct WordRecordEntry {
        uint32_t wordId = 0;
        std::string word;
        std::string explanationUtf8;
        bool answered = false;
        bool passed = false;
        bool skipped = false;
        int gold = 0;
        int exp = 0;
    };

    struct LineCell {
        char ch = 'a';
        int x = 0;
        int y = 0;
        int w = 40;
        int h = 40;
    };

    struct LineSeg {
        int x1 = 0;
        int y1 = 0;
        int x2 = 0;
        int y2 = 0;
    };

    struct DrumNote {
        char ch = 'a';
        int colorIdx = 1; // 1..3 -> icons/Drum/1..3.png
        int timeMs = 0;
    };

    SDL_Texture* nsrTex(uint32_t idx, int* w = nullptr, int* h = nullptr);
    SDL_Texture* fileTex(const std::string& relPath, int* w = nullptr, int* h = nullptr);
    std::string nsrTextUtf8(uint32_t idx) const;
    void destroyWordPicTex();
    void loadWordPicTex(uint32_t wordId);

    void rebuildFlatLessons();
    void pickRandomSchoolSubMode();
    const CwjlLesson* currentLesson() const;
    LsrWordState getWordStateCopy(uint32_t wordId) const;
    void beginPlaying();
    void setupRound();
    void finishWordRound(bool wasCorrect, bool skipped = false, bool showExcisePopup = false);
    void advanceFromExcise(int action); // 0 = redo, 1 = card, 2 = next
    void closeWordCardFromExcise();
    void finishGameSession();
    std::vector<CwjlWord> collectWordPool(const CwjlLesson& lesson) const;
    std::string normalizeAlphaWord(const std::string& s) const;
    std::vector<std::string> wrapUtf8Text(const std::string& s, int maxWidthPx, int fontSize) const;
    std::string generateRandomAlphaWord(size_t len);
    int getShotWordInGroup(int exclude1, int exclude2 = -1);
    void getShotOptionWords(int curIdx, const CwjlWord& cur, std::string& optA, std::string& optB);
    bool isSwimCharInButtons(char ch) const;
    void generateSwimButtons();
    void refreshSwimDisplayExample(bool revealAnswer = false);

    void getBalanceTileSize(char ch, int& outW, int& outH);
    int getBalanceTotalWidth();
    int getBalanceTileX(int idx);
    int getBalanceTileAt(int lx, int ly);
    void checkBalanceWord();

    std::vector<TimeInfoEntry> parseTimeInfoFile(const std::string& relPath) const;
    void buildColorTextChain(std::vector<ColorCharItem>& chain, const std::string& text,
                             int rectX, int rectY, int rectW, int color) const;
    void appendColorTextChainAt(std::vector<ColorCharItem>& chain, int startX,
                                int rectX, int rectY, int rectW, const std::string& text, int color) const;
    void recalcMusicColorLayout(std::vector<ColorCharItem>& chain, int rectX, int rectY, int rectW) const;
    void recalcDrumColorLayout(std::vector<ColorCharItem>& chain, int rectX, int rectY, int rectW) const;
    void startPianoRound();
    void updatePianoKeysForCursor();
    void commitPendingPianoReplayIfAny();

    void startDrumRound();
    bool isDrumRollEnd() const;
    bool isDrumChainFinished() const;
    void finishDrumPlay();

    int getLineCellAt(int lx, int ly, int marginPx) const;
    void getEraserTileSize(char ch, int& outW, int& outH);
    int getEraserStartX();
    int getEraserTileX(int idx);
    int getEraserTileAt(int lx, int ly);
    void generateBasketChoicesForCurrentBlank();
    void renderSchoolHeaderScrollBtns();

    void handleSelectGradeClick(int lx, int ly);
    void handleSelectLessonClick(int lx, int ly);
    void handleReviewSelectPnumClick(int lx, int ly);
    void handleReviewSelectLessonClick(int lx, int ly);
    void handleEditWordsClick(int lx, int ly);
    void handlePlayingClick(int lx, int ly);
    void handleResultClick(int lx, int ly);
    ReviewReportData buildReviewReport(std::time_t now) const;
    void openEditWordsStage();
    void openHelpForCurrentStage();
    std::string activeHelpTag() const;
    std::string loadHelpSectionUtf8(const std::string& tagUtf8) const;
    bool hitTestHonorItem(int lx, int ly, int& outIsCup, int& outIdx);
    std::vector<std::pair<std::string, std::string>> buildSchoolResultRows(int tab, int& outWrongCnt, int& outPassCnt, int& outSkipCnt) const;
    void closeResultAndContinue();

    void handleShotChoice(int optIdx);
    void handleSwimChar(char ch);
    void handleSwimBackspace();
    void handleBalanceEraseTile(int tileIdx);
    void handleMusicKey(int keyIdx);
    void handleDrumStrike();
    void handleBasketShoot();

    void renderReviewSelectPnum();
    void renderReviewSelectLesson();
    void renderSelectGrade();
    void renderSelectLesson();
    void renderEditWords();
    void renderPlaying();
    void renderExcisePopup();
    void renderResult();
    void renderHelpOverlay();

    void renderShotGame();
    void renderSwimGame();
    void renderBalanceGame();
    void renderHornorRoom();
    void renderPianoGame();
    void renderDrumGame();
    void renderLineGame();
    void renderEraserGame();
    void renderBasketGame();
    void renderBaseballGame();

    MiniGameHost m_host{};
    VenueKind m_venue = VenueKind::ShotGame;
    MiniGameStage m_stage = MiniGameStage::SelectLesson;
    SchoolSubMode m_schoolSub = SchoolSubMode::Piano;
    bool m_active = false;
    bool m_rewardGranted = false;
    HelpPopup m_helpPopup;
    ReviewReportData m_reviewReport;
    int m_reviewStageIdx = 0;
    int m_reviewLessonIdx = 0;
    int m_reviewLessonScroll = 0;
    int m_reviewAnimIdx = 0;
    double m_reviewAnimAccum = 0.0;
    int m_reviewPressedStage = -1;
    std::vector<uint32_t> m_pendingReviewWordIds;
    std::vector<bool> m_editWordSkipped;
    int m_editWordIdx = 0;
    int m_editWordScroll = 0;
    std::vector<CwjlWord> m_skipWords;

    std::mt19937 m_rng{std::random_device{}()};

    // Lesson selector & Record UI state
    std::vector<FlatLessonEntry> m_flatLessons;
    int m_flatIdx = 0;
    int m_flatScroll = 0;
    int m_gradeIdx = 0;
    int m_gradeScroll = 0;
    int m_lessonIdx = 0;
    int m_lessonScroll = 0;
    int m_difficulty = 0; // 0 = 初级, 1 = 中级, 2 = 高级
    int m_submode = 1;    // 0 = 已学词库, 1 = 挑战模式(全部词库)
    int m_mouseX = 0;
    int m_mouseY = 0;
    bool m_scrollDragging = false;
    int m_scrollDragGrabY = 0;

    // Session metrics & per-word tracking
    int m_qIndex = 0;
    int m_totalQuestions = 5;
    int m_correctCount = 0;
    int m_score = 0;
    int m_lastGoldEarned = 0;
    int m_lastExpEarned = 0;
    int m_lastPotentialEarned = 0;
    int m_lastCupsEarned = 0;
    int m_lastMedalsEarned = 0;
    bool m_reviewMode = false;
    std::vector<WordRecordEntry> m_records;
    int m_resultTab = 0; // 0..4 for WordQueueSchoolRecordWnd
    int m_resultScroll = 0;

    // Round pool & current target
    std::vector<CwjlWord> m_pool;
    std::vector<CwjlWord> m_roundWords;
    SDL_Texture* m_wordPicTex = nullptr;
    int m_wordPicW = 0;
    int m_wordPicH = 0;
    std::vector<std::string> m_explLines;
    int m_explPage = 0;

    // Feedback / ReadyGo / ExciseResultWnd state
    bool m_readyStarted = true;
    bool m_inFeedback = false;
    double m_feedbackTimer = 0.0;
    bool m_lastAnswerCorrect = false;
    bool m_inExciseResult = false;
    bool m_exciseShowCard = false;
    int m_wordCardTab = 0; // 0..6 on nsr_B5
    int m_animTick = 0;
    double m_animAccum = 0.0;

    // Venue-specific round state
    // ShotGameWnd (Arena 0)
    int m_shotState = 0; // 0 = walk-in (7 ticks), 1 = aiming/choosing, 2 = flight/result (10 ticks)
    int m_shotTick = 0;
    double m_shotTickAccum = 0.0;
    int m_shotState0Ticks = 7;
    int m_shotState1Ticks = 25;
    int m_shotState2Ticks = 10;
    std::array<std::string, 3> m_options{};
    int m_correctOptIdx = 0;
    int m_chosenOptIdx = -1;
    int m_shotStartX = 16;
    int m_shotDistX = 0;
    int m_shotPetX = 16;
    uint32_t m_shotActorSprite = 0xB2;
    int m_shotOptFontSize = 24;
    bool m_shotCanSound = false;

    // SwimGameWnd (Arena 1)
    std::string m_targetAlpha;
    std::string m_typedText;
    std::string m_swimTargetWord;
    std::string m_swimExamplePrefix;
    std::string m_swimExampleSuffix;
    std::string m_swimDisplayExample;
    std::array<char, 8> m_swimButtons{};
    int m_swimBtnCount = 0;
    int m_swimBtnOffset = 0;
    int m_swimState = 1; // 1 = race, 2 = 20-frame sprint finish
    bool m_swimWon = false;
    int m_swimTick = 0;
    double m_swimTickAccum = 0.0;
    int m_swimState1Ticks = 100;
    int m_swimState2Ticks = 20;
    int m_swimPoolScrollPx = 0;
    int m_swimScrollMax = 320;
    int m_swimPetX = 20;
    int m_swimRivalX = 68;
    bool m_swimCanSound = false;

    // BalanceWnd (Arena 2)
    std::string m_balanceTargetWord;
    std::string m_balanceTiles;
    int m_balanceState = 0; // 0 = 16-frame intro, 1 = 70-tick walk/erase, 2 = fast-forward + impact
    int m_balanceTick = 0;
    int m_balanceMaxTicks = 70;
    double m_balanceTickAccum = 0.0;
    bool m_balanceWaitingNext = false;
    double m_balancePostDelay = 0.0;
    int m_balanceOpIdx = 0; // 0..3 obstacle pair (bomb/hammer/stone/wood)
    int m_balanceObsVis = 0; // 0 = none, 1 = both, 2 = bottom only, 3 = top only
    int m_balanceWordMode = 0; // 0 = hidden, 1 = tile PNGs, 2 = 24pt bold result
    int m_balanceResult = 0; // 0 = undecided, 1 = right, 2 = wrong
    bool m_balanceHitPlayed = false;
    bool m_balanceCanSound = false;
    int m_balanceHandVisible = 0;
    int m_balanceHandX = 0;
    int m_balanceHandY = 0;
    int m_balanceEraserMode = 0; // 0 = none, 1 = dragging eraser1, 2 = eraser2/3 flash
    int m_balanceEraserX = 0;
    int m_balanceEraserY = 0;
    double m_balanceEraserFlashTimer = 0.0;
    int m_balanceSelectedIdx = -1;
    std::vector<SDL_Rect> m_balanceEraseRects;
    int m_balanceBgBaseScrollX = 0;
    int m_balanceBgScrollX = 0;
    int m_balancePetX = 24;
    int m_balancePetY = 90;
    int m_balanceRivalX = 53;
    int m_balanceRivalY = 52;
    int m_balanceObsDeltaX = 29;
    int m_balanceObsTopStartX = 277;
    int m_balanceObsTopX = 277;
    int m_balanceObsTopY = 60;
    int m_balanceObsBotX = 248;
    int m_balanceObsBotY = 102;
    int m_balanceObsTravelDist = 180;

    // HornorRoomWnd (6)
    int m_honorPage = 0;
    int m_honorDetailIsCup = -1; // -1 none, 1 cup, 0 medal
    int m_honorDetailIdx = 0;

    // Musician (Piano)
    std::vector<TimeInfoEntry> m_musicTimeInfo;
    int m_musicTrackIdx = 0;
    std::string m_musicMp3RelPath;
    std::vector<ColorCharItem> m_musicUpperChain;
    std::vector<ColorCharItem> m_musicLowerChain;
    int m_musicCursor = -1;
    std::string m_musicRelCategoryUtf8;
    std::string m_musicRelWord;
    std::array<char, 8> m_musicKeys{};
    std::vector<int> m_musicPressedKeys;
    int m_musicReplayMode = 0; // 0=input, 1=MP3 check timer, 2=manual replay
    double m_musicReplayAccum = 0.0;
    int m_musicManualTick = 0;
    int m_musicManualIdx = 0;
    bool m_musicCanSound = false;
    int m_musicKeyFlash = -1;
    double m_musicFlashTimer = 0.0;
    int m_musicMistakes = 0;
    bool m_musicMouseDown = false;

    // DrumMainWnd
    std::string m_drumExample;
    std::vector<ColorCharItem> m_drumChain;
    std::vector<DrumNote> m_drumNotes;
    int m_drumTrackIdx = 0;
    int m_drumScrollMs = 0;
    double m_drumTickAccum = 0.0;
    bool m_drumRolling = false;
    bool m_drumMouseDown = false;
    bool m_drumCanSound = false;
    int m_drumJudge = 0; // 0=none, 1=cool, 2=good, 3=bad, 4=miss
    double m_drumJudgeTimer = 0.0;

    // MainLineWindow
    std::string m_lineTargetWord;
    int m_lineGridN = 3;
    std::vector<LineCell> m_lineCells;
    std::vector<LineSeg> m_lineSegments;
    int m_lineLastCell = -1;
    int m_linePrevX = 0;
    int m_linePrevY = 0;
    bool m_lineDragging = false;
    bool m_lineMoved = false;
    int m_lineJudge = 0; // 0=none, 2=right, 4=error
    bool m_lineResultRight = false;
    double m_lineResultTimer = 0.0;
    std::vector<bool> m_lineVisited;

    // MainEraserWindow
    std::string m_eraserTargetWord;
    std::string m_eraserTiles;
    int m_eraserSelectedIdx = -1;
    int m_eraserPressX = 0;
    int m_eraserPressY = 0;
    int m_eraserPosX = 0;
    int m_eraserPosY = 0;
    bool m_eraserDragging = false;
    bool m_eraserMoved = false;
    int m_eraserMaxDistSq = 0;
    std::vector<SDL_Rect> m_eraserSmearRects;
    int m_eraserJudgePhase = 0; // 0=playing, 1=wait 200ms, 2=show check/cross until 2000ms
    bool m_eraserJudgeRight = false;
    double m_eraserJudgeTimer = 0.0;

    // SportsGame shared word (preserves case/punctuation)
    std::string m_sportsWord;

    // BasketGameWindow
    int m_basketState = 20; // 20=ReadyGo, 0/6/10=aiming, 1=flying, 14=win, 15=miss
    std::vector<int> m_basketBlankPositions;
    int m_basketBlankCursor = 0;
    std::array<char, 4> m_basketChoices{};
    int m_basketCorrectChoice = 0;
    int m_basketMoveY = 227;
    double m_basketTickAccum = 0.0;
    int m_basketBlinkTick = 0;
    int m_basketBallX = 120;
    int m_basketBallY = 200;
    bool m_basketBallRising = true;
    bool m_basketShotRight = false;
    int m_basketResultTick = 0;

    // BaseGameWindow (Baseball)
    int m_baseState = 0; // 0=ReadyGo, 1=aiming, 3=flying, 7=win, 9=miss
    std::string m_baseDisplay;
    std::string m_baseCutChunk;
    int m_baseCutGap = 0;
    int m_baseAimLane = -1; // 0..9 or -1
    bool m_baseAiming = false;
    int m_baseFlightLane = 0;
    int m_baseBallX = 137;
    int m_baseBallY = 180;
    int m_baseTextX = 142;
    int m_baseTextY = 210;
    bool m_baseShotRight = false;
    double m_baseTickAccum = 0.0;
    int m_baseResultTick = 0;
};

} // namespace pe
