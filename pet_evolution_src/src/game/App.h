#pragma once

#include "config/Keymap.h"
#include "formats/CwjlDict.h"
#include "formats/IniParser.h"
#include "formats/NfbiPack.h"
#include "formats/NwfPlayer.h"
#include "formats/RessPack.h"
#include "formats/SaveManager.h"
#include "formats/SysDict.h"
#include "game/MiniGames.h"
#include "ui/HelpPopup.h"
#include "ui/TextRenderer.h"
#include "video/VideoPlayer.h"

#include <SDL.h>
#include <SDL_mixer.h>
#include <array>
#include <deque>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace pe {

enum class SceneKind {
    StartMenu,
    VideoPlayer,
    HelpViewer,
    CreateTip,
    CreateSelf,
    CreateRecommend,
    PropertyList,
    NwfViewer,
    HomeRoom,
    MapView,
};

enum class HudOverlay {
    None,
    PetStatus,
    Backpack,
    TaskList,
    Help,
    SystemSet,
    QuickStatusTip,
    HomeDialog,
    NpcDialog,
    ShopPreview,
    HospitalPreview,
    LibraryPreview,
    BattlePreview,
    MiniGame,
};

struct InventorySlot {
    int itemId = 0;
    int count = 0;
};

enum class ShopStage {
    Greeting,
    Menu,
    TaskNotice,
    Farewell,
    Catalog,
    BuyConfirm,
    MoneyError,
    HelpTip,
};

enum class HospitalStage {
    Standing,
    HealthyMsg,
    Diagnose,
    Prescribe,
    ConfirmPay,
    HealedOk,
    PayFailed,
};

struct UiButton {
    std::string id;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    SDL_Texture* originTex = nullptr;
    SDL_Texture* pressTex = nullptr;
};

struct MapNpcInstance {
    int itemType = 0;
    int enable = 0;
    int npcId = 0;
    int posX = 0;
    int posY = 0;
    int walkToX = 0;
    int walkToY = 0;
    int headPng = 0;
    std::string nameUtf8;
    std::string wordsUtf8;
    std::vector<SDL_Texture*> frames;
    int frameW = 0;
    int frameH = 0;
};

struct MapMonsterInstance {
    int mapItemId = 0;
    int monsterId = 0;
    int level = 1;
    int selecAAR = 7;
    int enable = 1;
    bool visible = false;
    int tileX = 0;
    int tileY = 0;
    int cellW = 1;
    int cellH = 1;
    int headPng = 0;
    std::string nameUtf8;
    std::vector<SDL_Texture*> frames;
    int frameW = 0;
    int frameH = 0;
    std::vector<SDL_Texture*> battleFrames;
    int battleW = 0;
    int battleH = 0;
};

struct MapEventInstance {
    int mapItemId = 0;
    int itemType = 0; // 4 = MapRANDOMPOS, 6 = MapTRIGGEREVENT
    int itemId = 0;
    int eventId = 0;
    int enable = 0;
    int visible = 0;
    int posX = 0;
    int posY = 0;
    int walkToX = 0;
    int walkToY = 0;
    SDL_Texture* tex = nullptr;
    int w = 0;
    int h = 0;
};

enum class EncounterStage {
    None,
    SelectIntro,
    SelectMenu,
    AnswerIntro,
    AnswerChoices,
    Fight,
    MonsterDie,
    PrizeIntro,
    PrizeResult,
    PunishIntro,
    PunishResult,
    MapEventMsg,
};

enum class EncTipAction {
    None,
    CloseEncounter,
    ResumeFightAfterRunFail,
    ResumeSelectMenu,
};

struct EncounterData {
    int level = 1;
    int monsterId = 0;
    std::string nameUtf8;
    int charm = 1;
    int strong = 1;
    int brains = 1;
    int experience = 0;
    int thew = 1;
    int iconId = 0;
    int headPng = 0;
    int afterWarMoney = 0;
    int afterWarDropItemId = 0;
    int afterAnswerRewards = 0;
    int afterAnswerCount = 0;
    std::string afterAnswerWordsUtf8;
    int fallWarRewards = 0;
    int fallWarCount = 0;
    std::string fallWarWordsUtf8;
    std::string monsterWordsUtf8;
    std::vector<int> actionIds;
    int selecAAR = 7;
    bool canRunaway = true;
    int mapItemId = 0;
    int soundMonsterIdx = 1;
};

struct FightState {
    int petHp = 100;
    int petMaxHp = 100;
    int petAtb = 0;
    int petAtbMax = 100;
    int monHp = 100;
    int monMaxHp = 100;
    int monAtb = 0;
    int monAtbMax = 100;
    int petAtbSpeed = 10;
    int monAtbSpeed = 10;
    int monDmgToPet = 1;
    int petPhysDmg = 1;
    int petMagicDmg = 1;
    int attackType = 0; // 0 = physical, 1 = magic
    int petFrameIdx = 0;
    int monFrameIdx = 0;
    bool petAttacking = false;
    bool monAttacking = false;
    bool buttonsVisible = false;
    double atbTimer = 0.0;
    double attackTimer = 0.0;
    int dieDiv = 2;
    double dieTimer = 0.0;
    SDL_Texture* petHeadTex = nullptr;
    SDL_Texture* monHeadTex = nullptr;
    std::vector<SDL_Texture*> petPhysFrames;
    std::vector<SDL_Texture*> petMagicFrames;
    std::vector<SDL_Texture*> monActionFrames;
    int petStage = 1;
};

struct PendingMapAction {
    enum class Kind { None, Portal, NpcTalk, BuildingNotice, MonsterBattle };
    Kind kind = Kind::None;
    int targetMapId = 0;
    int destX = -1;
    int destY = -1;
    int npcId = 0;
    int headPng = 0;
    int functionId = 0;
    int monsterIdx = -1;
};

struct PendingHomeAction {
    enum class Kind { None, SwitchRoom, GoOutToWorld, EnterSleep, EnterBath };
    Kind kind = Kind::None;
    int targetRoom = 1;
    int targetX = 160;
    int targetY = 200;
    int itemIdx = -1;
};

enum class HomeActivity {
    None,
    Sleeping,
    Bathing
};

enum class UpgradeModal {
    None,
    Congratulation,
    PotentialOkTip,
    ExperienceOkTip
};

enum class BackpackModal {
    None,
    UseConfirm,
    DecorateConfirm,
    EquipInfo,
    BoxError,
    ByeError,
    FoodFull,
    FoodVeryFull
};

struct AppOptions {
    std::string rootDir;
    int initialScale = 3;
    bool smokeTest = false;
    bool skipIntro = false;
    bool startOnMap = false;
    int startMapId = 1;
};

class App {
public:
    static constexpr int kLogicalW = 320;
    static constexpr int kLogicalH = 240;
    static constexpr double kWalkSpeedPxPerSec = 68.0;

    explicit App(AppOptions opts);
    ~App();

    int run();

    std::vector<std::pair<int, int>> computeBfsPath(int startX, int startY, int goalX, int goalY) const;
    bool isWalkableTile(int tx, int ty) const;

private:
    bool initSdl(bool hiddenWindow);
    void shutdown();
    bool loadResources();
    void destroyTextures();

    SDL_Texture* loadTextureFile(const std::string& relPathFromPe, int* outW = nullptr, int* outH = nullptr);
    SDL_Texture* loadTextureFromMemory(const std::string& cacheKey, const std::vector<uint8_t>& bytes,
                                       int* outW = nullptr, int* outH = nullptr);
    SDL_Texture* getRessPicTexture(const std::string& packName, uint32_t picId,
                                   int* outW = nullptr, int* outH = nullptr);
    SDL_Texture* getItemIconTexture(const ItemDef& item, int* outW = nullptr, int* outH = nullptr);
    void stopBgm();
    void playBgm(const std::string& mp3Name);
    void playSfx(const std::string& relPath);
    void playWordSound(const std::string& word);
    void stopWordSound();
    bool isWordSoundPlaying() const;
    void playGameSound(const std::string& relPathFromPe);
    void stopGameSound();
    bool isGameSoundIdle() const;

    std::vector<int> getShopCatalogIds(int tab, int subTab = 0) const;
    std::vector<InventorySlot> getFilteredBag(int tab, int subTab = 0) const;
    std::vector<InventorySlot> getFilteredBagSub(int tab, int subTab, int replacePosFilter = -1) const;
    void openBackpack(int tab, int replaceHomeIdx = -1);
    void applyEquipStats(const ItemDef& item, int sign);
    bool useBackpackItem(int itemId);
    bool unequipSlot(int slotIdx);
    void handleBackpackClick(int lx, int ly);
    void renderBackpackOverlay();
    void addInventoryItem(int itemId, int qty);
    bool removeInventoryItem(int itemId, int qty);
    void openNpcDialog(const std::string& nameUtf8, const std::string& wordsUtf8, int headPng);
    void advanceNpcDialog();
    void refreshTaskList();
    void refreshTaskHints();
    void handleTaskListClick(int lx, int ly);
    void renderTaskListOverlay();
    void openShop();
    void openHospital();
    void openLibrary();
    void openSelectLibModal();
    void openHelpPopup(const std::string& tagUtf8);
    void openSystemSet();
    void applyAudioVolume(bool persistEnv = true);
    bool switchActiveTextbook(const std::string& libRelPath);
    std::string resolveDictPath(const std::string& libRelPath) const;
    void applyLibrarySearch();
    void openLibraryWordCard(uint32_t wordId);
    void closeLibraryWordCard();
    void handleLibraryClick(int lx, int ly);
    void renderLibraryOverlay();
    void handleSelectLibClick(int lx, int ly);
    void renderSelectLibOverlay();
    void handleSystemSetClick(int lx, int ly, bool& running);
    void renderSystemSetOverlay();
    bool isNursePixelHit(int lx, int ly) const;
    void handleShopClick(int lx, int ly);
    void handleHospitalClick(int lx, int ly);
    void renderNpcDialogOverlay();
    void renderShopOverlay();
    void renderHospitalOverlay();

    void handleEvent(const SDL_Event& ev, bool& running);
    void handleKeyAction(KeyAction act, SDL_Keycode rawKey, bool& running);
    void handleMouseMove(int lx, int ly);
    void handleMouseDown(int lx, int ly);
    void handleMouseUp(int lx, int ly, bool& running);

    void activateStartButton(size_t index, bool& running);
    bool startVideo(const std::string& relPathFromUsrDisk, const std::string& title, SceneKind returnScene);
    void finishVideo();
    void enterHelpScreen(const std::string& jpgRelPath);
    bool startNwf(const std::string& nwfNameUtf8, SceneKind returnScene);
    void finishNwf();
    bool isHomeFirstIn() const;
    bool isMapFirstIn() const;
    void openCreateTip();
    void createNewPetAndSave(int speciesId);
    bool loadFullSave();
    void savePetAndStudyState();
    void saveAllState();
    std::string saveDir() const;
    bool enterHome(int roomIdx = 1, int petCenterX = 55, int petFootY = 230);
    bool enterMap(int mapId, int spawnOverrideX = -1, int spawnOverrideY = -1);
    int petWalkStage() const;
    int petPortraitStage() const;
    void loadPetSprites(int petSpecies);
    void applyOfflineDecay(int64_t elapsedSec);
    void applyOnlineDecayHours(int hours);
    bool evaluateHomeDialogEvent(int& outType, std::string& outTextUtf8) const;
    bool checkAndApplyPetUpgrade();
    void applyPotentialAdd(int attrIndex);
    void applyPotentialAutoDistribute();

    void stopWalking(bool resetFrameToIdle = true);
    bool findNearestWalkable(int tx, int ty, int& outX, int& outY) const;
    void startWalkTo(int goalX, int goalY, PendingMapAction action);
    void executePendingMapAction();
    bool openMiniGameVenue(int functionId);
    void getCameraOrigin(int& outCamX, int& outCamY) const;

    void startHomeWalkTo(int targetX, int targetY, PendingHomeAction action);
    void executePendingHomeAction();
    static int judgeMapOrientation(double dx, double dy);
    static std::vector<std::pair<int, int>> generateHomeRoad(int sx, int sy, int gx, int gy);
    static int homeItemLayer(int position);
    int getHomeGridStep() const;
    SDL_Rect getHomeItemRect(const HomeItemDef& hi) const;
    bool homeDetectIntersects(int roomIdx, int layer, const SDL_Rect& testRect, int ignoreIdx, int* outHitIdx = nullptr) const;
    int pickHomeDecorationAt(int lx, int ly) const;
    bool homeCanMoveInDir(int homeIdx, int dir, int* outSwapIdx = nullptr) const;
    void updateHomeDecorArrows();
    void homeMoveSelected(int dir);
    bool homeAddDecoration(int itemId);
    bool homeReplaceDecoration(int homeIdx, int newItemId);
    bool homeDeleteDecoration(int homeIdx);
    void showHomeTip(const std::vector<std::string>& lines);
    std::vector<std::string> wrapDialogText(const std::string& utf8, int maxWidthPx, int fontSize = 12, bool bold = false);

    void update(double dt);
    void updateHomeWalking(double dt);
    void updateMapWalking(double dt);
    void render();

    void renderStartMenu();
    void renderVideoPlayer();
    void renderHelpViewer();
    void renderCreateTip();
    void renderCreateSelf();
    void renderCreateRecommend();
    void renderPropertyList();
    void renderNwfViewer();
    void renderStatusBar(int x, int y, int val, int maxVal);
    void renderHomeRoom();
    void renderMapView();
    void renderPopupHud(int btnX, int btnY, int barX, int barY, bool includeDecorate);
    void renderHudOverlay();
    void closeActiveOverlay();
    void updateWindowTitle();

    void loadFightFrameCounts();
    void applyMapRunData();
    void saveMapRunData(int mapId, int mapItemId, int enable, int visible);
    void triggerMonsterEncounter(int monsterIdx);
    void triggerMapEvent(int eventIdx);
    void startEncounterAnswer();
    void startEncounterFight();
    void enterEncounterPrize();
    void applyEncounterPrizeAndShow();
    void enterEncounterPunish();
    void applyEncounterPunishAndShow();
    void applyEncounterCost();
    int applyEnergyPercentLoss(double pct);
    void finishEncounter(bool isWin);
    void updateEncounter(double dt);
    void handleEncounterClick(int lx, int ly);
    void renderEncounterOverlay();
    void setEncounterDialogText(const std::string& utf8);
    void showEncounterTip(const std::vector<std::string>& lines, int x, int y, EncTipAction action);

    std::string assetPePath(const std::string& rel) const;
    std::string assetUsrDiskPath(const std::string& rel) const;
    static bool hitRect(int px, int py, int x, int y, int w, int h);

    AppOptions m_opts;
    Keymap m_keymap;

    SDL_Window* m_window = nullptr;
    SDL_Renderer* m_renderer = nullptr;
    bool m_audioReady = false;
    bool m_muted = false;
    int m_volume = MIX_MAX_VOLUME / 2;
    Mix_Music* m_currentMusic = nullptr;
    std::string m_currentMusicName;

    int m_scale = 3;
    SceneKind m_scene = SceneKind::StartMenu;

    // Resource packs, dictionary & global INI tables
    std::unordered_map<std::string, RessPack> m_ressPacks;
    NfbiPack m_nsrPack;
    NfbiPack m_upgradePack;
    CwjlDict m_dict;
    SysDict m_sysDict;
    MiniGameManager m_miniGames;
    IniFile m_itemsIni;
    IniFile m_monstersIni;
    IniFile m_npcsIni;
    IniFile m_eventsIni;
    IniFile m_imageIdIni;
    IniFile m_homeDialogIni;
    std::unordered_map<int, NpcDef> m_npcs;
    std::unordered_map<int, MonsterDef> m_monsters;
    std::unordered_map<int, EventDef> m_events;
    std::vector<FightQuestionDef> m_fightQuestions;
    std::unordered_map<std::string, int> m_fightFrameCounts;
    std::unordered_map<int, ItemDef> m_items;
    std::vector<HomeItemDef> m_defaultHomeItems;
    std::vector<HomeItemDef> m_homeItems;

    // Player stats & inventory state
    int m_playerGold = 200;
    int m_petExp = 100;
    int m_petPotential = 0;
    int m_petPotentialUsed = 0;
    int m_honorCups = 0;
    int m_honorMedals = 0;
    int m_contestWordNum = 0;
    int m_schoolWordNum = 0;
    int m_wordsLearned = 0;
    std::unordered_map<uint32_t, LsrWordState> m_lsrWordStates;
    std::string m_petNameUtf8 = "薇小朵";
    int m_petVocation = 2;
    int m_petLevel = 1;
    int m_petMaxLevel = 29;
    int m_petStrength = 30;
    int m_petWisdom = 30;
    int m_petAgility = 40;
    int m_petHunger = 100;
    int m_petMaxHunger = 100;
    int m_petEnergy = 100;
    int m_petMaxEnergy = 100;
    int m_petDear = 80;
    int m_petMaxDear = 100;
    int m_petCleanness = 100;
    int m_petMaxCleanness = 100;
    int m_petHealth = 80;
    int m_petMaxHealth = 100;
    int m_petMood = 80;
    int m_petMaxMood = 100;
    std::array<int32_t, 6> m_petBirth{};
    std::array<int32_t, 6> m_petLastSave{};
    std::array<int32_t, 5> m_equippedArms{};
    bool m_hasLoadedPet = false;
    TaskDatabase m_taskDb;
    NsrState m_nsrState;
    std::vector<InventorySlot> m_inventory;

    // Text renderer & Texture cache (owned)
    TextRenderer m_text;
    std::unordered_map<std::string, SDL_Texture*> m_texCache;
    std::unordered_map<std::string, std::pair<int, int>> m_texSizeCache;

    // Start menu assets (T_start_win)
    SDL_Texture* m_startBackTex = nullptr;
    std::array<UiButton, 6> m_startButtons{};
    int m_focusedBtn = 0;
    int m_pressedBtn = -1;

    // Help / Info viewer (MainHelpWnd)
    SDL_Texture* m_helpTex = nullptr;
    std::string m_helpName;

    // Video player (T_head_movie: head_movie.avi / demo.avi)
    VideoPlayer m_videoPlayer;
    SceneKind m_videoReturnScene = SceneKind::StartMenu;
    std::string m_videoTitle;

    // NWF cutscene viewer & MailHint indicator (QPetNwfPlayer / tip_flag)
    NwfPlayer m_nwfPlayer;
    SceneKind m_nwfReturnScene = SceneKind::HomeRoom;
    SDL_Texture* m_mailHintTex = nullptr;
    int m_mailHintW = 26;
    int m_mailHintH = 27;
    double m_mailBlinkTimer = 0.0;
    bool m_mailBlinkVisible = true;

    // New-game creation wizard & property list (#33)
    std::vector<std::string> m_createTipLines;
    double m_createTipScrollPx = 0.0;
    bool m_createTipAutoScroll = true;
    int m_createTipPressedBtn = -1;
    bool m_createTipDraggingScroll = false;
    int m_createTipDragGrabY = 0;

    int m_createSelfPetId = 1;
    int m_createSelfPressedBtn = -1;

    std::array<int, 4> m_recIndices{0, 0, 0, 0};
    int m_recOpenCombo = -1;
    int m_recPressedBtn = -1;

    bool m_nicknameEditing = false;
    std::string m_nicknameEditBuf;
    bool m_recreateConfirmOpen = false;
    int m_propPressedBtn = -1;

    // Home scene state (T_room: 0=bathroom, 1=parlor, 2=bedroom)
    int m_homeRoomIdx = 1;
    double m_homePetX = 55.0;
    double m_homePetY = 230.0;
    double m_homeTargetX = 55.0;
    double m_homeTargetY = 230.0;
    bool m_homeWalking = false;
    double m_homeWalkAccum = 0.0;
    std::deque<std::pair<int, int>> m_homeWalkWaypoints;
    PendingHomeAction m_homePendingAction{};
    HomeActivity m_homeActivity = HomeActivity::None;
    int m_homeActivityItemIdx = -1;
    double m_homeActivityTimer = 0.0;
    SDL_Texture* m_homeOutPortTex = nullptr;
    SDL_Texture* m_sleepTrackTex = nullptr;
    std::array<SDL_Texture*, 3> m_homeOutPortAnimTex{};
    SDL_Texture* m_doorPalorTex = nullptr;
    SDL_Texture* m_doorBathTex = nullptr;
    SDL_Texture* m_doorBedTex = nullptr;
    bool m_homeDecorateMode = false;
    int m_homeDecorSelectedIdx = -1;
    bool m_homeOperateMenuOpen = false;
    int m_homeOperateMenuX = 0;
    int m_homeOperateMenuY = 0;
    bool m_homeMoveArrowsVisible = false;
    bool m_homeCanMoveLeft = false;
    bool m_homeCanMoveRight = false;
    int m_homeMoveLeftSwapIdx = -1;
    int m_homeMoveRightSwapIdx = -1;
    SDL_Rect m_homeLeftArrowRect{0, 0, 16, 22};
    SDL_Rect m_homeRightArrowRect{0, 0, 16, 22};
    bool m_homeTipOpen = false;
    std::vector<std::string> m_homeTipLines;
    int m_homeReplaceItemIdx = -1;

    // Map scene state (QScreenWindows, maps 1..29)
    int m_currentMapId = 1;
    MapData m_map;
    std::vector<uint8_t> m_runtimeWalkable;
    SDL_Texture* m_mapBgTex = nullptr;
    std::vector<MapNpcInstance> m_mapNpcs;
    std::vector<MapMonsterInstance> m_mapMonsters;
    std::vector<MapEventInstance> m_mapEvents;
    double m_entityAnimTimer = 0.0;
    int m_entityAnimTick = 0;
    bool m_suppressPortalUntilMoved = false;
    int m_spawnTileX = 3;
    int m_spawnTileY = 11;

    SDL_Texture* m_sampleRessTex = nullptr;
    SDL_Texture* m_sampleNfbiTex = nullptr;

    // Pet sprites & map walking state
    int m_petSpecies = 1; // 1=chicken, 2=pig, 3=orangutan
    int m_petDir = 0;     // 0=front, 1=back, 2=left, 3=right
    int m_petFrame = 0;
    std::array<std::array<SDL_Texture*, 4>, 4> m_petFrames{};
    int m_petFrameW = 32;
    int m_petFrameH = 32;

    int m_petTileX = 3;
    int m_petTileY = 11;
    double m_petPxX = 60.0;
    double m_petPxY = 220.0;
    bool m_isWalking = false;
    int m_stepTargetTileX = 3;
    int m_stepTargetTileY = 11;
    std::deque<std::pair<int, int>> m_walkPath;
    double m_walkStepAccum = 0.0;
    PendingMapAction m_pendingAction{};

    // In-game HUD popup menu (no stamina bar, silent buttons)
    bool m_menuOpen = false;
    bool m_menuBtnPressed = false;
    int m_menuPressedIdx = -1;
    SDL_Texture* m_menuBtnOriginTex = nullptr;
    SDL_Texture* m_menuBtnPressTex = nullptr;
    SDL_Texture* m_hudBarBlueTex = nullptr;
    SDL_Texture* m_hudBarYellowTex = nullptr;
    SDL_Texture* m_hudBarRedTex = nullptr;
    std::array<UiButton, 6> m_popMenuButtons{}; // status, article, decorate, task, help, system

    // Interactive HUD overlays & interior previews
    HudOverlay m_hudOverlay = HudOverlay::None;
    int m_statusPage = 1;
    bool m_statusShapeOpen = false;
    int m_statusShapeIdx = 1;
    int m_statusShapePressedBtn = -1; // 0=close, 1=prev, 2=next
    int m_statusPressedBtn = -1;      // 0..3 = force/int/charm/auto
    double m_statDecayTimer = 0.0;
    double m_homeEnterElapsedSec = 0.0;
    double m_homeDialogTimer = 0.0;
    double m_homeDialogInterval = 30.0;
    int m_homeDialogType = 0;
    std::string m_homeDialogTextUtf8;
    UpgradeModal m_upgradeModal = UpgradeModal::None;
    int m_upgradeFrame = 0;
    double m_upgradeFrameTimer = 0.0;
    bool m_upgradeCanClose = false;
    bool m_upgradeTipQuitPressed = false;
    int m_backpackTab = 0;
    int m_backpackSubTab = 0;
    int m_backpackDropdownTab = -1;
    int m_backpackPage = 0;
    int m_backpackSelectedSlot = 0;
    BackpackModal m_backpackModal = BackpackModal::None;
    int m_backpackModalItemId = 0;
    int m_backpackEquipSlot = -1;
    std::string m_backpackModalMsgUtf8;
    std::vector<std::string> m_taskListNames;
    std::vector<std::string> m_taskHintNames;
    int m_taskSelectedIdx = 0;
    int m_taskListScroll = 0;
    int m_taskHintSelectedIdx = 0;
    int m_taskHintScroll = 0;
    int m_statusTipAnchorX = 160;
    int m_statusTipAnchorY = 120;
    int m_activeNpcHeadPng = 0;
    std::string m_activeNpcNameUtf8;
    std::string m_activeNpcWordsUtf8;
    std::vector<std::string> m_npcDialogLines;
    int m_npcDialogPageStart = 0;
    int m_activeMonsterIdx = -1;
    int m_activeMapEventIdx = -1;
    EncounterStage m_encStage = EncounterStage::None;
    EncounterData m_encData{};
    FightState m_fight{};
    SDL_Texture* m_encMonsterPreviewTex = nullptr;
    std::vector<std::string> m_encDialogLines;
    int m_encDialogPageStart = 0;
    std::string m_encResultSummaryUtf8;
    FightQuestionDef m_encQuestion{};
    std::array<SDL_Rect, 3> m_encSelectRects{};
    std::array<SDL_Rect, 3> m_encAnswerRects{};
    bool m_encTipOpen = false;
    bool m_encTipClosePressed = false;
    std::vector<std::string> m_encTipLines;
    int m_encTipX = 110;
    int m_encTipY = 120;
    EncTipAction m_encTipAction = EncTipAction::None;
    std::deque<std::pair<int, int>> m_savedWalkPath;
    int m_savedStepTargetX = 0;
    int m_savedStepTargetY = 0;
    bool m_savedWasWalking = false;
    PendingMapAction m_savedPendingAction{};

    ShopStage m_shopStage = ShopStage::Greeting;
    int m_shopTab = 0; // 0=consume, 1=decorate, 2=equip
    int m_shopSubTab = 0; // 0=all, 1..4=sub-category
    int m_shopDropdownTab = -1; // -1=closed, 0..2=open dropdown
    int m_shopCatalogRow = 0;
    int m_shopBagRow = 0;
    int m_shopScrollDragSide = -1; // -1=none, 0=catalog, 1=bag
    int m_shopScrollDragGrabY = 0;
    int m_mouseLogicalX = 0;
    int m_mouseLogicalY = 0;
    bool m_shopSelectIsBag = false;
    int m_shopSelectedItemId = 0;
    int m_shopBuyQty = 1;
    double m_shopInfoTimer = 0.0;
    std::string m_shopFeedbackUtf8;

    HospitalStage m_hospitalStage = HospitalStage::Standing;
    int m_hospitalTier = 0;
    std::vector<uint8_t> m_nurseAlphaMask;

    // #47 LibraryWnd / WordCardWnd / NsrSelectLibWnd
    std::string m_activeLibRelPath = "dict.bin";
    struct LibCandidate {
        std::string relPath;
        std::string rootNameUtf8;
    };
    bool m_selectLibOpen = false;
    std::vector<LibCandidate> m_libCandidates;
    int m_selectLibIdx = 0;
    int m_selectLibScroll = 0;
    bool m_selectLibScrollDragging = false;
    int m_selectLibScrollGrabY = 0;

    std::string m_libSearchText;
    int m_libScroll = 0;
    int m_libFocusIdx = 0;
    int m_libPressedBtn = -1;
    bool m_libScrollDragging = false;
    int m_libScrollGrabY = 0;
    bool m_libSoftKeyOpen = false;
    bool m_libCardOpen = false;
    CwjlWord m_libCardWord{};
    int m_libCardTab = 0;
    SDL_Texture* m_libCardPicTex = nullptr;
    int m_libCardPicW = 0;
    int m_libCardPicH = 0;

    // #50 T_help & system_set
    HelpPopup m_helpPopup;
    bool m_sysSetOpen = false;
    bool m_sysSetNoDemoMsgOpen = false;
    bool m_sysSetNoDemoClosePressed = false;

    SDL_Texture* m_statusPadTex = nullptr;
    SDL_Texture* m_petStatusBackTex = nullptr;
    std::array<SDL_Texture*, 3> m_petStatusPageTex{};
    SDL_Texture* m_backpackBackTex = nullptr;
    SDL_Texture* m_backpackBoxTex = nullptr;
    SDL_Texture* m_taskBgTex = nullptr;
    SDL_Texture* m_commHelpBackTex = nullptr;
    SDL_Texture* m_commHelpSliderTex = nullptr;
    SDL_Texture* m_syssetBackTex = nullptr;
    SDL_Texture* m_syssetSoundOnTex = nullptr;
    SDL_Texture* m_syssetSoundOffTex = nullptr;
    SDL_Texture* m_dialogBackTex = nullptr;
    SDL_Texture* m_dialogNextOriginTex = nullptr;
    SDL_Texture* m_dialogNextPressTex = nullptr;
    SDL_Texture* m_activeNpcHeadTex = nullptr;
    SDL_Texture* m_shopMainTex = nullptr;
    SDL_Texture* m_shopKeeperTex = nullptr;
    SDL_Texture* m_shopItemsTex = nullptr;
    SDL_Texture* m_shopBuyConfirmTex = nullptr;
    SDL_Texture* m_shopBuyDecorTex = nullptr;
    SDL_Texture* m_shopMoneyErrorTex = nullptr;
    SDL_Texture* m_shopInfoTex = nullptr;
    SDL_Texture* m_shopChoiceTex = nullptr;
    SDL_Texture* m_shopChoiceSaveTex = nullptr;
    std::array<SDL_Texture*, 3> m_shopTabUpTex{};
    std::array<SDL_Texture*, 3> m_shopTabDownTex{};
    std::array<SDL_Texture*, 3> m_shopMenuTex{};
    SDL_Texture* m_shopBuyUpTex = nullptr;
    SDL_Texture* m_shopBuyDownTex = nullptr;
    SDL_Texture* m_shopSellUpTex = nullptr;
    SDL_Texture* m_shopSellDownTex = nullptr;
    SDL_Texture* m_shopHelpUpTex = nullptr;
    SDL_Texture* m_shopHelpDownTex = nullptr;
    SDL_Texture* m_shopCloseUpTex = nullptr;
    SDL_Texture* m_shopCloseDownTex = nullptr;
    SDL_Texture* m_shopScrollThumbTex = nullptr;
    SDL_Texture* m_shopScrollTrackTex = nullptr;
    SDL_Texture* m_shopScrollUpTex = nullptr;
    SDL_Texture* m_shopScrollDownTex = nullptr;
    SDL_Texture* m_hospitalBackTex = nullptr;
    SDL_Texture* m_libraryBackTex = nullptr;
    SDL_Texture* m_libSearchUpTex = nullptr;
    SDL_Texture* m_libSearchDownTex = nullptr;
    SDL_Texture* m_libHelpUpTex = nullptr;
    SDL_Texture* m_libHelpDownTex = nullptr;
    SDL_Texture* m_libCloseUpTex = nullptr;
    SDL_Texture* m_libCloseDownTex = nullptr;
    SDL_Texture* m_libSliderTex = nullptr;
    std::array<SDL_Texture*, 4> m_drugTex{};
    SDL_Texture* m_fightBackTex = nullptr;
    SDL_Texture* m_fightSlotBackTex = nullptr;
    SDL_Texture* m_fightSlotBloodTex = nullptr;
    SDL_Texture* m_fightSlotEnergyTex = nullptr;
    SDL_Texture* m_fightRingTex = nullptr;
    SDL_Texture* m_fightBtnPhysTex = nullptr;
    SDL_Texture* m_fightBtnMagicTex = nullptr;
    SDL_Texture* m_fightBtnRunTex = nullptr;
    SDL_Texture* m_tipBlankTex = nullptr;
    SDL_Texture* m_tipCloseOriginTex = nullptr;
    SDL_Texture* m_tipClosePressTex = nullptr;
    std::unordered_map<std::string, Mix_Chunk*> m_sfxChunks;
    Mix_Chunk* m_wordVoiceChunk = nullptr;
    Mix_Chunk* m_gameSoundChunk = nullptr;
    static constexpr int kWordVoiceChannel = 0;
    static constexpr int kGameSoundChannel = 1;
};

} // namespace pe
