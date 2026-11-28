#include "game/App.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <SDL_image.h>
#ifdef _WIN32
#include <SDL_syswm.h>
#endif
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <queue>

namespace pe {

namespace {

std::filesystem::path fsFromUtf8(const std::string& utf8) {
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

std::vector<uint8_t> readWholeFileUtf8(const std::string& utf8Path) {
    std::ifstream in(fsFromUtf8(utf8Path), std::ios::binary | std::ios::ate);
    if (!in.is_open()) return {};
    auto sz = in.tellg();
    if (sz <= 0) return {};
    in.seekg(0, std::ios::beg);
    std::vector<uint8_t> data(static_cast<size_t>(sz));
    in.read(reinterpret_cast<char*>(data.data()), sz);
    if (!in) return {};
    return data;
}

const char* dirName(int dir) {
    switch (dir) {
        case 0: return "front";
        case 1: return "back";
        case 2: return "left";
        default: return "right";
    }
}

// Map HUD coordinates (QScreenWindows::InitPopMenu)
constexpr int kMapMenuBtnX = 250;
constexpr int kMapMenuBtnY = 205;
constexpr int kPopItemW = 36;
constexpr int kPopItemH = 18;
constexpr int kMenuBtnW = 65;
constexpr int kMenuBtnH = 30;
constexpr int kMapPopBarX = 70;
constexpr int kMapPopBarY = 210;

// Home HUD coordinates (T_room::T_room)
constexpr int kHomeMenuBtnX = 255;
constexpr int kHomeMenuBtnY = 210;
constexpr int kHomePopBarX = 34;
constexpr int kHomePopBarY = 210;
constexpr int kHomeFloorTopY = 165;
constexpr int kHomeFloorBotY = 236;

// UTF-8 constants for Chinese MP3 filenames in assets/pe/icons/sound/ & assets/usrdisk/sound/
constexpr const char* kStartMenuBgm =
    "\xE6\xB8\xB8\xE6\x88\x8F\xE4\xB8\xBB\xE7\x95\x8C\xE9\x9D\xA2\xE8\x83\x8C\xE6\x99\xAF\xE9\x9F\xB3\xE4\xB9\x90.mp3";
constexpr const char* kComicBgm =
    "\xE6\xBC\xAB\xE7\x94\xBB\xE8\x83\x8C\xE6\x99\xAF\xE9\x9F\xB3\xE4\xB9\x90.mp3";
constexpr const char* kHomeBgm =
    "\xE5\xAE\xA0\xE7\x89\xA9\xE5\xAE\xB6\xE8\x83\x8C\xE6\x99\xAF\xE9\x9F\xB3\xE4\xB9\x90 5.mp3";
constexpr const char* kHospitalBgm =
    "\xE8\x8D\xAF\xE5\xBA\x97\xE8\x83\x8C\xE6\x99\xAF\xE9\x9F\xB3\xE4\xB9\x90.mp3";

// Exact 35 intro story paragraphs from new_create_tip::draw_text_init (0x6cd330..0x6cdf00)
const char* const kCreateTipParagraphs[] = {
    "    神秘而美丽的幻希岛，是很多精灵梦寐以求的地方。传说这里四季如春，风景如画。在这里，可以学习到一生受用的知识，可以锻炼浑身是胆的勇气，也可以结识到世界上最诚挚的友情。正因为这里的与世隔绝，岛上的小精灵们无忧无虑的生活在这里，只有智者们悄悄的守护着一个古老的预言。",
    "    艾纳雷的到来打破了这种平静。",
    "    他自称是一位求知心切的误入者，多年来的漂泊只为了寻找传说中的智慧圣地--幻希岛。",
    "    他的真诚打动了智慧的长者，他的彬彬有礼打动了淳朴的小精灵。于是，九幽山的旁边建起了一座幻水宫，成立了博学竞技场。艾纳雷描述的岛外世界生动而有趣，竞技场里的智慧问答和可爱小礼物也让小精灵们兴致盎然。",
    "    意外出现在一个清晨，小精灵们像往常一样来到博学竞技场玩耍。答错了问题的时候，并没有像往常一样得到纠正，两边忽然冒出来的虫兵在他们来不及反抗的时候就将小精灵们囚禁了起来。并且强迫他们为幻水宫修建水晶塔。",
    "    当第37个小精灵被关起来的时候，终于惊动了岛主拉温德。他带着大智者瑞希尔和大力士雷伊斯来到幻水宫和艾纳雷理论，并且要他离开幻希岛。",
    "    面对幻希岛的长者们，艾纳雷撕去了往日温和有礼的面具，只是冷笑了数声，以小精灵们的安全为要挟，提出以决斗的方式来解决这件事情。",
    "    长者们被逼无奈之下答应了这个要求，他们有绝对的信心赢得艾纳雷，救出自己的子民和孩子。但艾纳雷的深藏不露反而使他们节节溃败，最终，除了大智者瑞希尔被虫兵逼的退守绿雪森林，岛主拉温德和大力士雷伊斯反而败给了艾纳雷并且被囚禁。",
    "    这对于幻希岛来说，不啻于一场惊天动地的灾变，艾纳雷带来的虫兵开始逐步占领幻希岛。以幻水宫为基地，九幽山、魔幻沼泽、艾泽湖，陆续落入虫兵的掌握。就连大智者瑞希尔带领幸存的小精灵们坚守的绿雪森林，也开始遭到攻击。",
    "    树枝被折断",
    "    叶片已经干枯",
    "    水晶碎屑一样飘落",
    "    浑沌而苦涩的湖水",
    "    扼住精灵的喉咙",
    "    高塔冰一样黯淡",
    "    撕咬精灵的天空",
    "    没有云朵的雪白",
    "    湖水丢却了她的温润",
    "    一如被折断的翅膀",
    "    在死去前躺下",
    "    血，无声的呜咽",
    "    森林，无力的啜泣",
    "    魔虫岛岛主之子艾纳雷的诡计入侵实现了千百年前的预言，神谕的开启近在眼前。",
    "    大智者瑞希尔一边指挥众精灵抗击虫兵，一边燃起祭祀的火焰。蓝色的火焰中浮现出的是三位英雄的样子：",
    "    岛主拉温德的儿子嘟嘟卡、大力士雷伊斯的侄子艾普伦、来自神秘国度的精灵鸟后裔薇小朵。",
    "    负载了全族安危的三位小英雄踏上了讨伐艾纳雷，拯救幻希岛的旅程。",
    "    艾泽湖的虫兵首领是代勒，艾纳雷手下的一名悍将。原本澄净的湖水在虫兵占领后变得浑浊不堪，原本居住在湖中的精灵也消失殆尽，只剩下变异的生物。",
    "    嘟嘟卡是一位天生的王者。他统帅的天赋让他带领着小精灵们溜进艾泽湖，成功的击败了代勒，污浊的湖水开始渐渐的透明。杂草丛生的湖边，孕育精灵的铃兰花悄悄的吐出了嫩芽。",
    "    魔幻沼泽，作为英雄们旅程的第二站，原本静谧安详的地方如今充斥了各种虫兵，变得阴森而恐怖。",
    "    薇小朵对整个幻希岛的地形熟悉无比，艾普伦力大无穷，潮水般的虫兵无法阻挡计谋和勇气并存的队伍前进的脚步。沼泽的安宁在逐渐恢复。",
    "    最后一站就是九幽山，山上的幻水宫是艾纳雷的大本营和根据地。那里囚禁着岛主拉温德和大力士雷伊斯，还有很多受到艾纳雷压迫的小精灵们。九幽山的地势险峻，峭壁高陡，给幻水宫形成了天然的屏障，要想突破相当的困难。",
    "    继续前进还是返回等待援助？",
    "    小英雄们选择了前者。",
    "    拯救家园是深刻在他们生命中的责任而不是命运。只有打败了艾纳雷，才能救出亲人和朋友……",
    "    在曾经的磨练中，小精灵们看到了朋友和自己的成长，学会了包容、理解、坚强、帮助，拥有了更多的智慧和力量。同样的理想和希望让他们有了更大的决定和勇气来拯救幻希岛，尽自己最大的努力保护原本美丽、和平的家园……"
};

constexpr int kCreateTipBoxX = 20;
constexpr int kCreateTipBoxY = 60;
constexpr int kCreateTipBoxW = 260;
constexpr int kCreateTipBoxH = 124;
constexpr int kCreateTipLineH = 15; // 12pt font height (~12) + 3px spacing (new_create_tip.c:578)
constexpr int kCreateTipScrollX = 290;
constexpr int kCreateTipScrollTrackY = 76;
constexpr int kCreateTipScrollTrackH = 92;
constexpr int kCreateTipSliderH = 24;

size_t utf8CodepointCount(const std::string& s) {
    size_t count = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0) != 0x80) ++count;
    }
    return count;
}

void popUtf8Codepoint(std::string& s) {
    while (!s.empty()) {
        unsigned char c = static_cast<unsigned char>(s.back());
        s.pop_back();
        if ((c & 0xC0) != 0x80) break;
    }
}

std::vector<std::string> wrapUtf8Lines(TextRenderer& text, const std::string& para, int fontSize, int maxWidth) {
    std::vector<std::string> lines;
    std::string cur;
    size_t i = 0;
    while (i < para.size()) {
        unsigned char c = static_cast<unsigned char>(para[i]);
        size_t len = 1;
        if ((c & 0xE0) == 0xC0) len = 2;
        else if ((c & 0xF0) == 0xE0) len = 3;
        else if ((c & 0xF8) == 0xF0) len = 4;
        if (i + len > para.size()) len = para.size() - i;

        std::string ch = para.substr(i, len);
        i += len;
        if (ch == "\r") continue;
        if (ch == "\n") {
            lines.push_back(cur);
            cur.clear();
            continue;
        }
        std::string candidate = cur + ch;
        int w = 0, h = 0;
        text.measureText(candidate, fontSize, false, 0, w, h);
        if (!cur.empty() && w > maxWidth) {
            lines.push_back(cur);
            cur = ch;
        } else {
            cur = std::move(candidate);
        }
    }
    if (!cur.empty()) lines.push_back(cur);
    return lines;
}

struct RecommendOptionGroup {
    int x = 205;
    int y = 55;
    std::array<const char*, 3> labels{};
    std::array<int, 3> values{};
    int count = 3;
};

constexpr std::array<RecommendOptionGroup, 4> kRecommendGroups = {{
    {205, 55, {"小学", "初中", "高中"}, {1, 2, 3}, 3},
    {205, 87, {"女", "男", ""}, {1, 2, 0}, 2},
    {205, 119, {"音乐/绘画", "读书/写作", "运动/逛街"}, {1, 5, 9}, 3},
    {205, 151, {"安静/细心", "聪明/热情", "独立/果断"}, {1, 5, 9}, 3},
}};

struct HospitalTierDef {
    int cost;
    const char* drugName;
    const char* words;
};

const HospitalTierDef& getHospitalTierDef(int tier) {
    static constexpr HospitalTierDef kTiers[5] = {
        {0, "", "您好，现在您的身体一切正常。记得要经常锻炼，这样才能保持身体健康哦！"},
        {100, "绿雪草药", "真不幸，您已身体不舒服，不过别担心，我马上给您开药。您需要(绿雪草药)一瓶，价格100金币，您现在就服用吗？"},
        {300, "魔幻药水", "真不幸，您已身患小病，不过别担心，我马上给您开药。您需要(魔幻药水)一瓶，价格300金币，您现在就服用吗？"},
        {500, "九幽灵芝", "真不幸，您已身患重病，不过别担心，我马上给您开药。您需要(九幽灵芝)一瓶，价格500金币，您现在就服用吗？"},
        {700, "冰封人参", "真不幸，您已身患绝症，不过别担心，我马上给您开药。您需要(冰封人参)一瓶，价格700金币，您现在就服用吗？"},
    };
    return kTiers[std::clamp(tier, 0, 4)];
}

// Shop scrollbar geometry matching backdrop.png & GraphScrollBar (ShoppingArea / DepositArea)
constexpr int kShopLeftScrollX = 138;
constexpr int kShopRightScrollX = 289;
constexpr int kShopScrollW = 16;
constexpr int kShopScrollUpY = 77;
constexpr int kShopScrollArrowH = 16;
constexpr int kShopScrollTrackY = 93;
constexpr int kShopScrollTrackH = 88;
constexpr int kShopScrollDownY = 181;
constexpr int kShopThumbH = 24;
constexpr int kShopThumbTravel = kShopScrollTrackH - kShopThumbH;

int shopCatalogMaxRow(size_t itemCount) {
    return std::max(0, static_cast<int>(itemCount) - 3);
}

int shopBagMaxRow(size_t itemCount) {
    return std::max(0, (static_cast<int>(itemCount) + 2) / 3 - 3);
}

int shopThumbYForRow(int row, int maxRow) {
    if (maxRow <= 0) return kShopScrollTrackY;
    int clamped = std::clamp(row, 0, maxRow);
    return kShopScrollTrackY +
           static_cast<int>(std::lround(static_cast<double>(clamped) * kShopThumbTravel / static_cast<double>(maxRow)));
}

int shopRowForThumbY(int thumbY, int maxRow) {
    if (maxRow <= 0) return 0;
    int offset = std::clamp(thumbY, kShopScrollTrackY, kShopScrollTrackY + kShopThumbTravel) - kShopScrollTrackY;
    return std::clamp(
        static_cast<int>(std::lround(static_cast<double>(offset) * maxRow / static_cast<double>(kShopThumbTravel))),
        0, maxRow);
}

} // namespace

App::App(AppOptions opts)
    : m_opts(std::move(opts)), m_scale(std::clamp(m_opts.initialScale, 1, 5)) {}

App::~App() {
    shutdown();
}

std::string App::assetPePath(const std::string& rel) const {
    return m_opts.rootDir + "/assets/pe/" + rel;
}

std::string App::assetUsrDiskPath(const std::string& rel) const {
    return m_opts.rootDir + "/assets/usrdisk/" + rel;
}

bool App::hitRect(int px, int py, int x, int y, int w, int h) {
    return px >= x && px < x + w && py >= y && py < y + h;
}

bool App::initSdl(bool hiddenWindow) {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0) {
        std::cerr << "[SDL] SDL_Init failed: " << SDL_GetError() << "\n";
        return false;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");

    Uint32 winFlags = SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE;
    if (hiddenWindow) winFlags = SDL_WINDOW_HIDDEN;

    m_window = SDL_CreateWindow(
        "Pet Evolution - 宠物创世纪 (Win32 Port)",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        kLogicalW * m_scale,
        kLogicalH * m_scale,
        winFlags);
    if (!m_window) {
        std::cerr << "[SDL] SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        return false;
    }

#ifdef _WIN32
    {
        SDL_SysWMinfo wmInfo;
        SDL_VERSION(&wmInfo.version);
        if (SDL_GetWindowWMInfo(m_window, &wmInfo)) {
            HWND hwnd = wmInfo.info.win.window;
            HINSTANCE hinst = GetModuleHandleW(nullptr);
            HICON hBig = static_cast<HICON>(LoadImageW(
                hinst, MAKEINTRESOURCEW(101), IMAGE_ICON,
                GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
            HICON hSmall = static_cast<HICON>(LoadImageW(
                hinst, MAKEINTRESOURCEW(101), IMAGE_ICON,
                GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
            if (hBig) SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hBig));
            if (hSmall) SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hSmall));
        }
    }
#endif

    m_renderer = SDL_CreateRenderer(m_window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!m_renderer) {
        m_renderer = SDL_CreateRenderer(m_window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!m_renderer) {
        std::cerr << "[SDL] SDL_CreateRenderer failed: " << SDL_GetError() << "\n";
        return false;
    }

    SDL_RenderSetLogicalSize(m_renderer, kLogicalW, kLogicalH);
    SDL_RenderSetIntegerScale(m_renderer, SDL_TRUE);

    int imgFlags = IMG_INIT_PNG | IMG_INIT_JPG;
    if ((IMG_Init(imgFlags) & imgFlags) != imgFlags) {
        std::cerr << "[SDL_image] IMG_Init warning: " << IMG_GetError() << "\n";
    }

    int mixFlags = MIX_INIT_MP3;
    Mix_Init(mixFlags);
    if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048) == 0) {
        m_audioReady = true;
        Mix_ReserveChannels(2);
        Mix_VolumeMusic(m_volume);
    } else {
        std::cerr << "[SDL_mixer] Mix_OpenAudio warning (continuing muted): " << Mix_GetError() << "\n";
    }
    return true;
}

void App::destroyTextures() {
    m_miniGames.clearCachedTextures();
    m_text.clear();
    for (auto& kv : m_texCache) {
        if (kv.second) SDL_DestroyTexture(kv.second);
    }
    m_texCache.clear();
    m_texSizeCache.clear();

    m_startBackTex = nullptr;
    for (auto& b : m_startButtons) {
        b.originTex = nullptr;
        b.pressTex = nullptr;
    }
    m_helpTex = nullptr;
    m_homeOutPortTex = nullptr;
    m_sleepTrackTex = nullptr;
    m_homeOutPortAnimTex.fill(nullptr);
    m_doorPalorTex = nullptr;
    m_doorBathTex = nullptr;
    m_doorBedTex = nullptr;
    m_mapBgTex = nullptr;
    m_mapNpcs.clear();
    m_mapMonsters.clear();
    m_mapEvents.clear();
    m_sampleRessTex = nullptr;
    m_sampleNfbiTex = nullptr;
    for (auto& dirArr : m_petFrames) {
        dirArr.fill(nullptr);
    }
    m_menuBtnOriginTex = nullptr;
    m_menuBtnPressTex = nullptr;
    m_hudBarBlueTex = nullptr;
    m_hudBarYellowTex = nullptr;
    m_hudBarRedTex = nullptr;
    for (auto& b : m_popMenuButtons) {
        b.originTex = nullptr;
        b.pressTex = nullptr;
    }
    m_statusPadTex = nullptr;
    m_petStatusBackTex = nullptr;
    m_petStatusPageTex.fill(nullptr);
    m_backpackBackTex = nullptr;
    m_backpackBoxTex = nullptr;
    m_taskBgTex = nullptr;
    m_commHelpBackTex = nullptr;
    m_syssetBackTex = nullptr;
    m_syssetSoundOnTex = nullptr;
    m_syssetSoundOffTex = nullptr;
    m_dialogBackTex = nullptr;
    m_dialogNextOriginTex = nullptr;
    m_dialogNextPressTex = nullptr;
    m_activeNpcHeadTex = nullptr;
    m_shopMainTex = nullptr;
    m_shopKeeperTex = nullptr;
    m_shopItemsTex = nullptr;
    m_shopBuyConfirmTex = nullptr;
    m_shopMoneyErrorTex = nullptr;
    m_shopInfoTex = nullptr;
    m_shopScrollThumbTex = nullptr;
    m_shopScrollTrackTex = nullptr;
    m_shopScrollUpTex = nullptr;
    m_shopScrollDownTex = nullptr;
    m_hospitalBackTex = nullptr;
    m_libraryBackTex = nullptr;
    m_drugTex.fill(nullptr);
    m_fightBackTex = nullptr;
    m_fightSlotBackTex = nullptr;
    m_fightSlotBloodTex = nullptr;
    m_fightSlotEnergyTex = nullptr;
    m_fightRingTex = nullptr;
    m_fightBtnPhysTex = nullptr;
    m_fightBtnMagicTex = nullptr;
    m_fightBtnRunTex = nullptr;
    m_tipBlankTex = nullptr;
    m_tipCloseOriginTex = nullptr;
    m_tipClosePressTex = nullptr;
    m_encMonsterPreviewTex = nullptr;
    m_fight.petHeadTex = nullptr;
    m_fight.monHeadTex = nullptr;
    m_fight.petPhysFrames.clear();
    m_fight.petMagicFrames.clear();
    m_fight.monActionFrames.clear();
    m_mailHintTex = nullptr;
}

void App::shutdown() {
    if (m_hasLoadedPet && !m_opts.smokeTest) {
        saveAllState();
    }
    m_nwfPlayer.close();
    m_videoPlayer.close();
    stopBgm();
    stopWordSound();
    stopGameSound();
    m_sysDict.shutdown();
    for (auto& kv : m_sfxChunks) {
        if (kv.second) Mix_FreeChunk(kv.second);
    }
    m_sfxChunks.clear();
    destroyTextures();
    if (m_audioReady) {
        Mix_CloseAudio();
        m_audioReady = false;
    }
    Mix_Quit();
    IMG_Quit();
    if (m_renderer) {
        SDL_DestroyRenderer(m_renderer);
        m_renderer = nullptr;
    }
    if (m_window) {
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
    }
    SDL_Quit();
}

SDL_Texture* App::loadTextureFromMemory(const std::string& cacheKey, const std::vector<uint8_t>& bytes,
                                        int* outW, int* outH) {
    if (!cacheKey.empty()) {
        auto it = m_texCache.find(cacheKey);
        if (it != m_texCache.end()) {
            auto sit = m_texSizeCache.find(cacheKey);
            if (sit != m_texSizeCache.end()) {
                if (outW) *outW = sit->second.first;
                if (outH) *outH = sit->second.second;
            }
            return it->second;
        }
    }
    if (bytes.empty() || !m_renderer) return nullptr;
    SDL_RWops* rw = SDL_RWFromConstMem(bytes.data(), static_cast<int>(bytes.size()));
    if (!rw) return nullptr;
    SDL_Surface* surf = IMG_Load_RW(rw, 1);
    if (!surf) {
        std::cerr << "[IMG] IMG_Load_RW failed (" << cacheKey << "): " << IMG_GetError() << "\n";
        return nullptr;
    }
    SDL_Texture* tex = SDL_CreateTextureFromSurface(m_renderer, surf);
    int w = surf->w;
    int h = surf->h;
    SDL_FreeSurface(surf);
    if (outW) *outW = w;
    if (outH) *outH = h;
    if (tex && !cacheKey.empty()) {
        m_texCache.emplace(cacheKey, tex);
        m_texSizeCache.emplace(cacheKey, std::make_pair(w, h));
    }
    return tex;
}

SDL_Texture* App::loadTextureFile(const std::string& relPathFromPe, int* outW, int* outH) {
    std::string key = "file:" + relPathFromPe;
    auto it = m_texCache.find(key);
    if (it != m_texCache.end()) {
        auto sit = m_texSizeCache.find(key);
        if (sit != m_texSizeCache.end()) {
            if (outW) *outW = sit->second.first;
            if (outH) *outH = sit->second.second;
        }
        return it->second;
    }
    auto bytes = readWholeFileUtf8(assetPePath(relPathFromPe));
    if (bytes.empty()) {
        return nullptr;
    }
    return loadTextureFromMemory(key, bytes, outW, outH);
}

SDL_Texture* App::getRessPicTexture(const std::string& packName, uint32_t picId, int* outW, int* outH) {
    std::string key = "ress:" + packName + ":" + std::to_string(picId);
    auto it = m_texCache.find(key);
    if (it != m_texCache.end()) {
        auto sit = m_texSizeCache.find(key);
        if (sit != m_texSizeCache.end()) {
            if (outW) *outW = sit->second.first;
            if (outH) *outH = sit->second.second;
        }
        return it->second;
    }

    auto pit = m_ressPacks.find(packName);
    if (pit == m_ressPacks.end()) return nullptr;
    auto bytes = pit->second.getPicBytes(picId);
    if (bytes.empty()) return nullptr;
    return loadTextureFromMemory(key, bytes, outW, outH);
}

SDL_Texture* App::getItemIconTexture(const ItemDef& item, int* outW, int* outH) {
    const int hi = (item.id >> 16) & 0xFFFF;
    const char* primary = "consume.bin";
    if (hi >= 0x0100 && hi <= 0x0106) primary = "decorate.bin";
    else if (hi == 0x0107) primary = "primp.bin";
    else if (hi >= 0x0108 && hi <= 0x010A) primary = "equip.bin";

    if (item.iconId > 0) {
        const uint32_t pid = static_cast<uint32_t>(item.iconId);
        if (SDL_Texture* t = getRessPicTexture(primary, pid, outW, outH)) return t;

        for (const char* pack : {"consume.bin", "decorate.bin", "primp.bin", "equip.bin", "misson.bin"}) {
            if (std::string(pack) == primary) continue;
            if (SDL_Texture* t = getRessPicTexture(pack, pid, outW, outH)) return t;
        }
        if (SDL_Texture* t = loadTextureFile("icons/" + std::to_string(item.iconId) + ".png", outW, outH)) {
            return t;
        }
    }

    // Fallback: look up item ID -> picture ID directly inside RES\0 itemTable (e.g. 回家符 17629185 has icon=0 in INI)
    const uint32_t uid = static_cast<uint32_t>(item.id);
    auto tryPackByItemId = [&](const char* pack) -> SDL_Texture* {
        auto pit = m_ressPacks.find(pack);
        if (pit == m_ressPacks.end()) return nullptr;
        uint32_t binPic = pit->second.findPicIdByItemId(uid);
        return (binPic != 0) ? getRessPicTexture(pack, binPic, outW, outH) : nullptr;
    };
    if (SDL_Texture* t = tryPackByItemId(primary)) return t;
    for (const char* pack : {"consume.bin", "decorate.bin", "primp.bin", "equip.bin", "misson.bin"}) {
        if (std::string(pack) == primary) continue;
        if (SDL_Texture* t = tryPackByItemId(pack)) return t;
    }
    return nullptr;
}

void App::stopBgm() {
    if (m_currentMusic) {
        Mix_HaltMusic();
        Mix_FreeMusic(m_currentMusic);
        m_currentMusic = nullptr;
    }
    m_currentMusicName.clear();
}

void App::playBgm(const std::string& mp3Name) {
    if (!m_audioReady || mp3Name.empty()) return;

    std::string fullPath;
    for (const std::string& candidate : {assetUsrDiskPath("sound/" + mp3Name),
                                         assetPePath("icons/sound/" + mp3Name)}) {
        if (std::filesystem::exists(fsFromUtf8(candidate))) {
            fullPath = candidate;
            break;
        }
    }

    if (fullPath.empty()) {
        // Original firmware/UsrDisk omits bmusic10to17.mp3 and bmusic28to29.mp3; stop previous track instead of substituting
        if (!m_currentMusicName.empty() || Mix_PlayingMusic()) {
            stopBgm();
        }
        std::cout << "[Audio] Missing BGM (not present in firmware): " << mp3Name << "\n";
        return;
    }

    if (m_currentMusicName == mp3Name && Mix_PlayingMusic()) return;

    stopBgm();
    m_currentMusic = Mix_LoadMUS(fullPath.c_str());
    if (!m_currentMusic) {
        std::cerr << "[Audio] Mix_LoadMUS failed (" << fullPath << "): " << Mix_GetError() << "\n";
        return;
    }
    m_currentMusicName = mp3Name;
    if (!m_muted) {
        Mix_PlayMusic(m_currentMusic, -1);
    }
}

void App::playSfx(const std::string& relPath) {
    if (!m_audioReady || m_muted || relPath.empty()) return;
    auto it = m_sfxChunks.find(relPath);
    Mix_Chunk* chunk = nullptr;
    if (it != m_sfxChunks.end()) {
        chunk = it->second;
    } else {
        auto bytes = readWholeFileUtf8(assetPePath(relPath));
        if (!bytes.empty()) {
            if (SDL_RWops* rw = SDL_RWFromConstMem(bytes.data(), static_cast<int>(bytes.size()))) {
                chunk = Mix_LoadWAV_RW(rw, 1);
            }
        }
        m_sfxChunks.emplace(relPath, chunk);
    }
    if (chunk) {
        Mix_VolumeChunk(chunk, m_volume);
        Mix_PlayChannel(-1, chunk, 0);
    }
}

bool App::isGameSoundIdle() const {
    if (!m_audioReady) return true;
    return Mix_Playing(kGameSoundChannel) == 0;
}

void App::stopGameSound() {
    if (m_audioReady) {
        Mix_HaltChannel(kGameSoundChannel);
    }
    if (m_gameSoundChunk) {
        Mix_FreeChunk(m_gameSoundChunk);
        m_gameSoundChunk = nullptr;
    }
}

void App::playGameSound(const std::string& relPathFromPe) {
    stopGameSound();
    if (!m_audioReady || m_muted || relPathFromPe.empty()) return;
    auto bytes = readWholeFileUtf8(assetPePath(relPathFromPe));
    if (bytes.empty()) return;
    SDL_RWops* rw = SDL_RWFromConstMem(bytes.data(), static_cast<int>(bytes.size()));
    if (!rw) return;
    Mix_Chunk* chunk = Mix_LoadWAV_RW(rw, 1);
    if (!chunk) return;
    m_gameSoundChunk = chunk;
    Mix_VolumeChunk(m_gameSoundChunk, m_volume);
    Mix_PlayChannel(kGameSoundChannel, m_gameSoundChunk, 0);
}

bool App::isWordSoundPlaying() const {
    if (!m_audioReady) return false;
    return Mix_Playing(kWordVoiceChannel) != 0;
}

void App::stopWordSound() {
    if (m_audioReady) {
        Mix_HaltChannel(kWordVoiceChannel);
    }
    if (m_wordVoiceChunk) {
        Mix_FreeChunk(m_wordVoiceChunk);
        m_wordVoiceChunk = nullptr;
    }
}

void App::playWordSound(const std::string& word) {
    if (!m_audioReady || m_muted || word.empty()) return;
    // Matches SysDict::playSound: do not interrupt an active pronunciation clip
    if (isWordSoundPlaying()) return;
    std::vector<uint8_t> mp3 = m_sysDict.loadWordMp3(word);
    if (mp3.empty()) return;
    SDL_RWops* rw = SDL_RWFromConstMem(mp3.data(), static_cast<int>(mp3.size()));
    if (!rw) return;
    Mix_Chunk* chunk = Mix_LoadWAV_RW(rw, 1);
    if (!chunk) return;
    if (m_wordVoiceChunk) {
        Mix_FreeChunk(m_wordVoiceChunk);
        m_wordVoiceChunk = nullptr;
    }
    m_wordVoiceChunk = chunk;
    Mix_VolumeChunk(m_wordVoiceChunk, m_volume);
    Mix_PlayChannel(kWordVoiceChannel, m_wordVoiceChunk, 0);
}

bool App::loadResources() {
    bool kmOk = m_keymap.loadFromFile(m_opts.rootDir + "/keymap.yaml");
    std::cout << "[Keymap] Loaded keymap.yaml: " << (kmOk ? "OK" : "FALLBACK DEFAULTS")
              << " (" << m_keymap.bindings().size() << " bindings)\n";

    bool iniOk = true;
    iniOk &= m_itemsIni.load(assetPePath("ini/Items.ini"));
    iniOk &= m_monstersIni.load(assetPePath("ini/monsters.ini"));
    iniOk &= m_npcsIni.load(assetPePath("ini/npcs.ini"));
    iniOk &= m_eventsIni.load(assetPePath("ini/events.ini"));
    iniOk &= m_imageIdIni.load(assetPePath("ini/imageIDset.ini"));
    iniOk &= m_homeDialogIni.load(assetPePath("ini/home_dialog.ini"));
    m_npcs = loadNpcsFromIni(assetPePath("ini/npcs.ini"));
    m_monsters = loadMonstersFromIni(assetPePath("ini/monsters.ini"));
    m_events = loadEventsFromIni(assetPePath("ini/events.ini"));
    m_fightQuestions = loadFightQuestions(assetPePath("question.txt"));
    loadFightFrameCounts();
    m_items = loadItemsFromIni(assetPePath("ini/Items.ini"));
    m_defaultHomeItems = loadHomeItemsFromIni(assetPePath("ini/Homes.ini"));
    m_homeItems = m_defaultHomeItems;
    if (m_inventory.empty()) {
        for (const auto& [id, qty] : std::array<std::pair<int, int>, 3>{
                 {{17563649, 3}, {17498113, 2}, {17301581, 1}}}) {
            if (m_items.find(id) != m_items.end()) {
                addInventoryItem(id, qty);
            }
        }
    }
    std::cout << "[INI] Core tables loaded: " << (iniOk ? "OK" : "PARTIAL")
              << " (Items=" << m_itemsIni.getInt("system", "count")
              << ", Monsters=" << m_monsters.size()
              << ", NPCs=" << m_npcs.size()
              << ", Homes=" << m_homeItems.size()
              << ", Events=" << m_eventsIni.getInt("system", "count") << ")\n";

    const char* ressNames[] = {"consume.bin", "decorate.bin", "equip.bin", "misson.bin", "primp.bin"};
    for (const char* rn : ressNames) {
        RessPack pack;
        std::string p = assetPePath(std::string("icons/ress/") + rn);
        if (!pack.load(p)) {
            std::cerr << "[RES\\0] Failed to load: " << p << "\n";
            return false;
        }
        m_ressPacks.emplace(rn, std::move(pack));
    }

    if (!m_nsrPack.load(assetPePath("icons/nsr/nsr_res.dat"))) {
        std::cerr << "[NFBI] Failed to load nsr_res.dat\n";
        return false;
    }
    if (!m_upgradePack.load(assetUsrDiskPath("upgrade_pic.dat"))) {
        std::cerr << "[NFBI] Failed to load upgrade_pic.dat\n";
        return false;
    }

    if (SaveManager::loadNsrFile(saveDir(), m_nsrState)) {
        m_contestWordNum = m_nsrState.contestWordNum;
        m_schoolWordNum = m_nsrState.schoolWordNum;
        int libIdx = std::clamp(m_nsrState.defaultLibId - 1, 0,
                                std::max(0, static_cast<int>(m_nsrState.libPaths.size()) - 1));
        if (!m_nsrState.libPaths.empty() && !m_nsrState.libPaths[static_cast<size_t>(libIdx)].empty()) {
            m_activeLibRelPath = m_nsrState.libPaths[static_cast<size_t>(libIdx)];
        }
    }
    {
        bool soundOn = !m_muted;
        int vol = m_volume;
        if (SaveManager::loadSysEnv(saveDir(), soundOn, vol)) {
            m_muted = !soundOn;
            m_volume = std::clamp(vol, 0, MIX_MAX_VOLUME);
            applyAudioVolume(false);
        }
    }

    if (!m_dict.load(resolveDictPath(m_activeLibRelPath))) {
        m_activeLibRelPath = "dict.bin";
        if (!m_dict.load(assetUsrDiskPath("dict.bin"))) {
            std::cerr << "[CWJL] Failed to load dict.bin\n";
            return false;
        }
    }
    size_t lessonCount = 0;
    for (const auto& g : m_dict.grades()) lessonCount += g.lessons.size();
    std::cout << "[CWJL] Loaded dict.bin (" << m_dict.rootNameUtf8()
              << "): grades=" << m_dict.grades().size()
              << ", lessons=" << lessonCount
              << ", azWords=" << m_dict.totalWordCount()
              << ", maxWordId=" << m_dict.maxWordId() << "\n";

    m_sysDict.init(m_opts.rootDir + "/assets");
    std::cout << "[SysDict] NewKeBiao=" << (m_sysDict.isNkbLoaded() ? m_sysDict.nkbEntryCount() : 0)
              << ", realmp3=" << (m_sysDict.isRealMp3Loaded() ? m_sysDict.mp3EntryCount() : 0)
              << ", longman_idx=" << (m_sysDict.isLongmanIndexLoaded() ? m_sysDict.longmanEntryCount() : 0)
              << "\n";

    const auto& consumeEntries = m_ressPacks.at("consume.bin").entries();
    if (!consumeEntries.empty()) {
        m_sampleRessTex = getRessPicTexture("consume.bin", consumeEntries.front().picId);
    }
    if (m_nsrPack.entryCount() > 0) {
        m_sampleNfbiTex = loadTextureFromMemory("nfbi:0", m_nsrPack.getEntryBytes(0));
    }

    // Start Menu assets
    m_startBackTex = loadTextureFile("icons/start_back.png");
    if (!m_startBackTex) return false;

    struct BtnSpec {
        const char* id;
        int x;
        int y;
        const char* origin;
        const char* press;
    };
    const std::array<BtnSpec, 6> specs = {{
        {"start",     39,  152, "icons/btn_origin_start.png",     "icons/btn_press_start.png"},
        {"help",      158, 152, "icons/btn_origin_help.png",      "icons/btn_press_help.png"},
        {"developer", 39,  177, "icons/btn_origin_developer.png", "icons/btn_press_developer.png"},
        {"animation", 158, 177, "icons/btn_origin_animation.png", "icons/btn_press_animation.png"},
        {"sysset",    39,  202, "icons/btn_origin_sysset.png",    "icons/btn_press_sysset.png"},
        {"quit",      158, 202, "icons/btn_origin_quit.png",      "icons/btn_press_quit.png"},
    }};
    for (size_t i = 0; i < specs.size(); ++i) {
        UiButton& btn = m_startButtons[i];
        btn.id = specs[i].id;
        btn.x = specs[i].x;
        btn.y = specs[i].y;
        btn.originTex = loadTextureFile(specs[i].origin, &btn.w, &btn.h);
        btn.pressTex = loadTextureFile(specs[i].press);
        if (!btn.originTex || !btn.pressTex) return false;
    }

    // Authentic popup menu assets (no stamina bar!)
    m_menuBtnOriginTex = loadTextureFile("icons/btn_origin_home_menu.png");
    m_menuBtnPressTex = loadTextureFile("icons/btn_press_home_menu.png");
    m_hudBarBlueTex = loadTextureFile("icons/status_tip_slot_blue.png");
    m_hudBarYellowTex = loadTextureFile("icons/status_tip_slot_yellow.png");
    m_hudBarRedTex = loadTextureFile("icons/status_tip_slot_red.png");

    // 6 popup menu buttons: status, article, decorate, task, help, system
    const std::array<BtnSpec, 6> popSpecs = {{
        {"status",   0, 0, "icons/menu_base_status_origin.png",   "icons/menu_base_status_press.png"},
        {"article",  0, 0, "icons/menu_base_article_origin.png",  "icons/menu_base_article_press.png"},
        {"decorate", 0, 0, "icons/menu_base_decorate_origin.png", "icons/menu_base_decorate_press.png"},
        {"task",     0, 0, "icons/menu_base_task_origin.png",     "icons/menu_base_task_press.png"},
        {"help",     0, 0, "icons/menu_base_help_origin.png",     "icons/menu_base_help_press.png"},
        {"system",   0, 0, "icons/menu_base_system_origin.png",   "icons/menu_base_system_press.png"},
    }};
    for (size_t i = 0; i < popSpecs.size(); ++i) {
        UiButton& btn = m_popMenuButtons[i];
        btn.id = popSpecs[i].id;
        btn.w = kPopItemW;
        btn.h = kPopItemH;
        btn.originTex = loadTextureFile(popSpecs[i].origin);
        btn.pressTex = loadTextureFile(popSpecs[i].press);
        if (!btn.originTex || !btn.pressTex) return false;
    }

    // Home assets
    m_homeOutPortTex = loadTextureFile("icons/home_outPort.png");
    m_sleepTrackTex = loadTextureFile("icons/track.png");
    m_homeOutPortAnimTex[0] = loadTextureFile("icons/home_outPort_animation_0.png");
    m_homeOutPortAnimTex[1] = loadTextureFile("icons/home_outPort_animation_1.png");
    m_homeOutPortAnimTex[2] = loadTextureFile("icons/home_outPort_animation_2.png");
    m_doorPalorTex = loadTextureFile("icons/doorplate_palor.png");
    m_doorBathTex = loadTextureFile("icons/doorplate_bathroom.png");
    m_doorBedTex = loadTextureFile("icons/doorplate_bedroom.png");

    // Pre-decode all Homes.ini furniture pictures from decorate.bin
    for (const auto& hi : m_homeItems) {
        if (hi.pictureId > 0) {
            if (!getRessPicTexture("decorate.bin", static_cast<uint32_t>(hi.pictureId))) {
                std::cerr << "[Home] Missing decorate.bin picture " << hi.pictureId << "\n";
                return false;
            }
        }
    }

    // HUD sub-panel & interior preview textures
    m_statusPadTex = loadTextureFile("icons/home_dialog_pet_status_pad.png");
    m_petStatusBackTex = loadTextureFile("icons/pet_status_back.png");
    m_petStatusPageTex[0] = loadTextureFile("icons/pet_status_page_1_back.png");
    m_petStatusPageTex[1] = loadTextureFile("icons/pet_status_page_2_back.png");
    m_petStatusPageTex[2] = loadTextureFile("icons/pet_status_page_3_back.png");
    m_backpackBackTex = loadTextureFile("icons/backpack/backdrop.png");
    m_backpackBoxTex = loadTextureFile("icons/backpack/button/box.png");
    m_taskBgTex = loadTextureFile("icons/task/bg.png");
    m_commHelpBackTex = loadTextureFile("icons/comm_help_back.png");
    m_commHelpSliderTex = loadTextureFile("icons/comm_help_slider.png");
    m_syssetBackTex = loadTextureFile("icons/sysset_back.jpg");
    m_syssetSoundOnTex = loadTextureFile("icons/sysset_btn_opensound1.png");
    m_syssetSoundOffTex = loadTextureFile("icons/sysset_btn_closesound1.png");
    m_dialogBackTex = loadTextureFile("icons/public/Dialog.png");
    m_dialogNextOriginTex = loadTextureFile("icons/btn_origin_dialog_next.png");
    m_dialogNextPressTex = loadTextureFile("icons/btn_press_dialog_next.png");
    m_shopMainTex = loadTextureFile("icons/shop/shop_back.png");
    m_shopKeeperTex = loadTextureFile("icons/shop/524320.png");
    m_shopItemsTex = loadTextureFile("icons/shop/backdrop.png");
    m_shopBuyConfirmTex = loadTextureFile("icons/shop/backdrop_bye.png");
    m_shopBuyDecorTex = loadTextureFile("icons/shop/backdrop_zx.png");
    m_shopMoneyErrorTex = loadTextureFile("icons/shop/money_error.png");
    m_shopInfoTex = loadTextureFile("icons/shop/information.png");
    m_shopChoiceTex = loadTextureFile("icons/shop/choice_shop.png");
    m_shopChoiceSaveTex = loadTextureFile("icons/shop/choice_save.png");
    m_shopTabUpTex[0] = loadTextureFile("icons/shop/button/consume_up.png");
    m_shopTabUpTex[1] = loadTextureFile("icons/shop/button/adorn_up.png");
    m_shopTabUpTex[2] = loadTextureFile("icons/shop/button/equip_up.png");
    m_shopTabDownTex[0] = loadTextureFile("icons/shop/button/consume_down.png");
    m_shopTabDownTex[1] = loadTextureFile("icons/shop/button/adorn_down.png");
    m_shopTabDownTex[2] = loadTextureFile("icons/shop/button/equip_down.png");
    m_shopMenuTex[0] = loadTextureFile("icons/shop/button/_consume_menu.png");
    m_shopMenuTex[1] = loadTextureFile("icons/shop/button/_decorate_menu.png");
    m_shopMenuTex[2] = loadTextureFile("icons/shop/button/_equipment_menu.png");
    m_shopBuyUpTex = loadTextureFile("icons/shop/button/buy_up.png");
    m_shopBuyDownTex = loadTextureFile("icons/shop/button/buy_down.png");
    m_shopSellUpTex = loadTextureFile("icons/shop/button/placing_up.png");
    m_shopSellDownTex = loadTextureFile("icons/shop/button/placing_down.png");
    m_shopHelpUpTex = loadTextureFile("icons/shop/button/help_up.png");
    m_shopHelpDownTex = loadTextureFile("icons/shop/button/help_down.png");
    m_shopCloseUpTex = loadTextureFile("icons/shop/button/_close_up.png");
    m_shopCloseDownTex = loadTextureFile("icons/shop/button/_close_down.png");
    m_shopScrollThumbTex = loadTextureFile("icons/shop/button/to_bar.png");
    m_shopScrollTrackTex = loadTextureFile("icons/shop/button/to_bar_line.png");
    m_shopScrollUpTex = loadTextureFile("icons/shop/button/up_up.png");
    m_shopScrollDownTex = loadTextureFile("icons/shop/button/down_up.png");
    m_hospitalBackTex = loadTextureFile("icons/hospital_back.png");
    {
        SDL_Surface* nurseSurf = IMG_Load(assetPePath("icons/nurse.png").c_str());
        if (nurseSurf) {
            SDL_Surface* rgba = SDL_ConvertSurfaceFormat(nurseSurf, SDL_PIXELFORMAT_RGBA32, 0);
            SDL_FreeSurface(nurseSurf);
            if (rgba) {
                m_nurseAlphaMask.assign(static_cast<size_t>(kLogicalW * kLogicalH), 0);
                int maxW = std::min(kLogicalW, rgba->w);
                int maxH = std::min(kLogicalH, rgba->h);
                for (int py = 0; py < maxH; ++py) {
                    const auto* row = reinterpret_cast<const uint8_t*>(rgba->pixels) + py * rgba->pitch;
                    for (int px = 0; px < maxW; ++px) {
                        m_nurseAlphaMask[static_cast<size_t>(py * kLogicalW + px)] = row[px * 4 + 3];
                    }
                }
                SDL_FreeSurface(rgba);
            }
        }
    }
    m_libraryBackTex = loadTextureFile("icons/library/lib_win_back.png");
    m_libSearchUpTex = loadTextureFile("icons/library/search_up.png");
    m_libSearchDownTex = loadTextureFile("icons/library/search_down.png");
    m_libHelpUpTex = loadTextureFile("icons/library/help_up.png");
    m_libHelpDownTex = loadTextureFile("icons/library/help_down.png");
    m_libCloseUpTex = loadTextureFile("icons/library/close_up.png");
    m_libCloseDownTex = loadTextureFile("icons/library/close_down.png");
    m_libSliderTex = loadTextureFile("icons/library/scrollBar_slider.png");
    for (int i = 0; i < 4; ++i) {
        m_drugTex[static_cast<size_t>(i)] = loadTextureFile("icons/drug/" + std::to_string(i + 1) + ".png");
    }
    m_fightBackTex = loadTextureFile("icons/random_trigger_fight_back.png");
    m_fightSlotBackTex = loadTextureFile("icons/fight_slot_back.png");
    m_fightSlotBloodTex = loadTextureFile("icons/fight_slot_blood.png");
    m_fightSlotEnergyTex = loadTextureFile("icons/fight_slot_energy.png");
    m_fightRingTex = loadTextureFile("icons/fight_ring.png");
    m_fightBtnPhysTex = loadTextureFile("icons/btn_origin_random_trigger_fight_physical.png");
    m_fightBtnMagicTex = loadTextureFile("icons/btn_origin_random_trigger_fight_magic.png");
    m_fightBtnRunTex = loadTextureFile("icons/btn_origin_random_trigger_fight_runaway.png");
    m_tipBlankTex = loadTextureFile("icons/tip_blank.png");
    m_tipCloseOriginTex = loadTextureFile("icons/public/btn_origin_close.png");
    m_tipClosePressTex = loadTextureFile("icons/public/btn_press_close.png");
    m_mailHintTex = loadTextureFile("icons/public/MailHint.png", &m_mailHintW, &m_mailHintH);

    loadTextureFile("icons/public/btn_origin_close.png");
    loadTextureFile("icons/public/btn_origin_help.png");
    loadTextureFile("icons/btn_origin_petStatus_left_arrow.png");
    loadTextureFile("icons/btn_origin_petStatus_right_arrow.png");
    loadTextureFile("icons/btn_origin_petStatus_articles.png");
    loadTextureFile("icons/btn_origin_petStatus_shape.png");
    loadTextureFile("icons/backpack/button/close_up.png");
    loadTextureFile("icons/backpack/button/consume_heng_up.png");
    loadTextureFile("icons/backpack/button/consume_heng_down.png");
    loadTextureFile("icons/backpack/button/decorate_heng_up.png");
    loadTextureFile("icons/backpack/button/decorate_heng_down.png");
    loadTextureFile("icons/backpack/button/equip_heng_up.png");
    loadTextureFile("icons/backpack/button/equip_heng_down.png");
    loadTextureFile("icons/backpack/button/left_up.png");
    loadTextureFile("icons/backpack/button/right_up.png");

    if (!m_menuBtnOriginTex || !m_statusPadTex || !m_petStatusBackTex || !m_backpackBackTex ||
        !m_taskBgTex || !m_commHelpBackTex || !m_syssetBackTex || !m_dialogBackTex ||
        !m_shopMainTex || !m_hospitalBackTex || !m_fightBackTex) {
        std::cerr << "[HUD] Missing one or more core UI textures\n";
        return false;
    }

    loadPetSprites(1);

    if (m_opts.startOnMap) {
        if (!enterMap(std::clamp(m_opts.startMapId, 1, 29))) {
            return false;
        }
    } else if (!m_opts.smokeTest && !m_opts.skipIntro &&
               startVideo("head_movie.avi", "\xE5\xBC\x80\xE5\x9C\xBA\xE5\x8A\xA8\xE7\x94\xBB", SceneKind::StartMenu)) {
        // Playing opening intro video (head_movie.avi) before entering StartMenu
    } else {
        m_scene = SceneKind::StartMenu;
        playBgm(kStartMenuBgm);
    }

    return true;
}

int App::petWalkStage() const {
    return std::clamp((m_petLevel - 1) / 10 + 1, 1, 3);
}

int App::petPortraitStage() const {
    return std::clamp((m_petLevel - 1) / 5 + 1, 1, 6);
}

void App::loadPetSprites(int petSpecies) {
    m_petSpecies = std::clamp(petSpecies, 1, 3);
    int stage = petWalkStage();
    for (int d = 0; d < 4; ++d) {
        for (int f = 0; f < 4; ++f) {
            std::string rel = "icons/walk_animation/pet" + std::to_string(m_petSpecies) +
                              "_level_" + std::to_string(stage) + "_" + dirName(d) + "_" + std::to_string(f + 1) + ".png";
            int w = 0, h = 0;
            m_petFrames[static_cast<size_t>(d)][static_cast<size_t>(f)] = loadTextureFile(rel, &w, &h);
            if (w > 0 && h > 0) {
                m_petFrameW = w;
                m_petFrameH = h;
            }
        }
    }
}

void App::applyOfflineDecay(int64_t elapsedSec) {
    int hours = static_cast<int>(std::llabs(elapsedSec) / 3600);
    if (hours <= 0) return;
    int sum = std::max(1, m_petStrength + m_petWisdom + m_petAgility);
    int str = std::max(1, m_petStrength);
    int wis = std::max(1, m_petWisdom);
    int agi = std::max(1, m_petAgility);
    m_petHunger = std::max(1, m_petHunger - ((sum * m_petLevel * hours) / str) / 5);
    m_petCleanness = std::max(1, m_petCleanness - ((sum * m_petLevel * hours) / agi) / 5);
    m_petMood = std::max(1, m_petMood - ((sum * m_petLevel * hours) / wis) / 5);
    m_petDear = std::max(1, m_petDear - hours / 5);
}

void App::applyOnlineDecayHours(int hours) {
    if (hours <= 0) return;
    int sum = std::max(1, m_petStrength + m_petWisdom + m_petAgility);
    int str = std::max(1, m_petStrength);
    int wis = std::max(1, m_petWisdom);
    int agi = std::max(1, m_petAgility);

    m_petEnergy = std::clamp(m_petEnergy - ((str * str) / sum) * hours, 1, std::max(1, m_petMaxEnergy));

    m_petHunger = std::clamp(m_petHunger - (sum * m_petLevel * hours) / str, 1, std::max(1, m_petMaxHunger));
    double hungerRatio = static_cast<double>(m_petHunger) / std::max(1, m_petMaxHunger);
    if (hungerRatio < 0.3) {
        m_petHealth -= ((sum * m_petLevel * hours * 3) / 2) / str;
    } else if (hungerRatio < 0.5) {
        m_petHealth -= ((sum * m_petLevel * hours * 6) / 5) / str;
    }

    m_petCleanness = std::clamp(m_petCleanness - (sum * m_petLevel * hours) / agi, 1, std::max(1, m_petMaxCleanness));
    double cleanRatio = static_cast<double>(m_petCleanness) / std::max(1, m_petMaxCleanness);
    if (cleanRatio < 0.3) {
        m_petHealth -= ((sum * m_petLevel * hours * 3) / 2) / agi;
    } else if (cleanRatio < 0.5) {
        m_petHealth -= ((sum * m_petLevel * hours * 6) / 5) / agi;
    }

    m_petMood = std::clamp(m_petMood - (sum * m_petLevel * hours) / wis, 1, std::max(1, m_petMaxMood));
    double moodRatio = static_cast<double>(m_petMood) / std::max(1, m_petMaxMood);
    if (moodRatio < 0.3) {
        m_petHealth -= ((sum * m_petLevel * hours * 3) / 2) / wis;
    } else if (moodRatio < 0.5) {
        m_petHealth -= ((sum * m_petLevel * hours * 6) / 5) / wis;
    }

    m_petDear = std::clamp(m_petDear - hours * 2, 1, std::max(1, m_petMaxDear));

    if (hungerRatio > 0.5 && cleanRatio > 0.5 && moodRatio > 0.5) {
        m_petHealth += hours * 2;
    }
    m_petHealth = std::clamp(m_petHealth, 1, std::max(1, m_petMaxHealth));
    if (m_hasLoadedPet && !m_opts.smokeTest) {
        savePetAndStudyState();
    }
}

bool App::evaluateHomeDialogEvent(int& outType, std::string& outTextUtf8) const {
    std::string sec = std::to_string(std::clamp(m_petSpecies, 1, 3));
    double hungerRatio = static_cast<double>(m_petHunger) / std::max(1, m_petMaxHunger);
    double healthRatio = static_cast<double>(m_petHealth) / std::max(1, m_petMaxHealth);
    double moodRatio = static_cast<double>(m_petMood) / std::max(1, m_petMaxMood);
    double dearRatio = static_cast<double>(m_petDear) / std::max(1, m_petMaxDear);

    const char* key = nullptr;
    if (hungerRatio < 0.1) {
        outType = 4; key = "dialog_3";
    } else if (hungerRatio < 0.4) {
        outType = 4; key = "dialog_4";
    } else if (hungerRatio < 0.5) {
        outType = 4; key = "dialog_5";
    } else if (hungerRatio < 0.7) {
        outType = 4; key = "dialog_6";
    } else if (healthRatio < 0.2) {
        outType = 6; key = "dialog_7";
    } else if (healthRatio < 0.5) {
        outType = 6; key = "dialog_8";
    } else {
        bool hasReview = false;
        for (const auto& [wid, st] : m_lsrWordStates) {
            (void)wid;
            if (st.practiceNum > 0 && st.reviewStage < 5) {
                hasReview = true;
                break;
            }
        }
        if (hasReview) {
            outType = 1; key = "dialog_9";
        } else if (static_cast<int>(m_homeEnterElapsedSec) / 60 >= 31) {
            outType = 0; key = "dialog_1";
        } else if ((moodRatio > 0.1 && moodRatio < 0.5) || (dearRatio > 0.1 && dearRatio < 0.5)) {
            outType = 0; key = "dialog_2";
        } else {
            int r = (std::rand() % 3) + 1;
            if (r == 1) { outType = 5; key = "dialog_random_1"; }
            else if (r == 2) { outType = 0; key = "dialog_random_2"; }
            else { outType = 5; key = "dialog_random_3"; }
        }
    }
    outTextUtf8 = m_homeDialogIni.getString(sec, key);
    return !outTextUtf8.empty();
}

bool App::checkAndApplyPetUpgrade() {
    static constexpr int kExperienceData[29] = {
        100,    310,    740,    1500,   2700,   4450,   6860,   10040,  14100,  19150,
        25300,  32600,  41340,  51540,  63100,  76400,  91460,  108390, 127300, 148300,
        171500, 197010, 224940, 254000, 288500, 324350, 363060, 404740, 449500,
    };
    static constexpr int kPotTier[3] = {40, 80, 120};

    if (m_petLevel >= m_petMaxLevel || m_petLevel >= 29) {
        return false;
    }

    int reqPot = 0;
    int rem = m_petLevel;
    int tierIdx = 0;
    while (rem > 9 && tierIdx < 2) {
        reqPot += kPotTier[tierIdx] * 10;
        rem -= 10;
        ++tierIdx;
    }
    reqPot += kPotTier[tierIdx] * rem;

    int totalPot = m_petPotential + m_petPotentialUsed;
    bool upgraded = false;
    while (m_petLevel < m_petMaxLevel && m_petLevel < 29 &&
           totalPot >= reqPot && m_petExp >= kExperienceData[m_petLevel]) {
        ++m_petLevel;
        reqPot += kPotTier[std::clamp((m_petLevel - 1) / 10, 0, 2)];
        upgraded = true;
    }

    if (upgraded) {
        m_upgradeModal = UpgradeModal::Congratulation;
        m_upgradeFrame = 0;
        m_upgradeFrameTimer = 0.0;
        m_upgradeCanClose = false;
        loadPetSprites(m_petSpecies);

    if (m_petLastSave[0] >= 2000) {
        std::tm lt{};
        lt.tm_year = m_petLastSave[0] - 1900;
        lt.tm_mon = std::clamp(m_petLastSave[1] - 1, 0, 11);
        lt.tm_mday = std::clamp(m_petLastSave[2], 1, 31);
        lt.tm_hour = std::clamp(m_petLastSave[3], 0, 23);
        lt.tm_min = std::clamp(m_petLastSave[4], 0, 59);
        lt.tm_sec = std::clamp(m_petLastSave[5], 0, 59);
        lt.tm_isdst = -1;
        std::time_t savedT = std::mktime(&lt);
        std::time_t nowT = std::time(nullptr);
        if (savedT > 0 && nowT > savedT) {
            applyOfflineDecay(static_cast<int64_t>(nowT - savedT));
        }
    }
    m_statDecayTimer = 0.0;
        auto row = SaveManager::getPetPropertyInitRow(m_petVocation);
        m_petMaxEnergy = row[0] * m_petLevel + m_petStrength * 2 + m_petWisdom + m_petAgility;
        m_petEnergy = m_petMaxEnergy;
        m_petMaxHunger = row[4] * m_petLevel + 70;
        m_petHunger = m_petMaxHunger;
        m_petMaxCleanness = row[7] * m_petLevel + 70;
        m_petCleanness = m_petMaxCleanness;
        m_petMaxDear = row[6] * m_petLevel + 70;
        m_petDear = m_petMaxDear;
        return true;
    }

    if (m_petExp < kExperienceData[m_petLevel]) {
        if (totalPot >= reqPot) {
            m_upgradeModal = UpgradeModal::PotentialOkTip;
            m_upgradeTipQuitPressed = false;
        }
    } else {
        m_upgradeModal = UpgradeModal::ExperienceOkTip;
        m_upgradeTipQuitPressed = false;
    }
    return false;
}

void App::applyPotentialAdd(int attrIndex) {
    if (m_petPotential <= 0) return;
    if (attrIndex == 0) {
        m_petStrength += (m_petVocation == 0) ? 2 : 1;
    } else if (attrIndex == 1) {
        m_petWisdom += (m_petVocation == 1) ? 2 : 1;
    } else if (attrIndex == 2) {
        m_petAgility += (m_petVocation == 2) ? 2 : 1;
    } else {
        return;
    }
    --m_petPotential;
    ++m_petPotentialUsed;
}

void App::applyPotentialAutoDistribute() {
    if (m_petPotential <= 0) return;
    while (m_petPotential > 0) {
        applyPotentialAdd(0);
        applyPotentialAdd(1);
        applyPotentialAdd(2);
    }
}

bool App::isWalkableTile(int tx, int ty) const {
    if (tx < 0 || ty < 0 || tx >= m_map.width || ty >= m_map.height) return false;
    size_t idx = static_cast<size_t>(ty * m_map.width + tx);
    if (idx >= m_runtimeWalkable.size()) return false;
    return m_runtimeWalkable[idx] != 0;
}

void App::stopWalking(bool resetFrameToIdle) {
    m_isWalking = false;
    m_walkPath.clear();
    m_walkStepAccum = 0.0;
    m_pendingAction = PendingMapAction{};
    m_stepTargetTileX = m_petTileX;
    m_stepTargetTileY = m_petTileY;
    m_petPxX = static_cast<double>(m_petTileX * m_map.gridWidth);
    m_petPxY = static_cast<double>(m_petTileY * m_map.gridHeight);
    if (resetFrameToIdle) m_petFrame = 0;
}

bool App::findNearestWalkable(int tx, int ty, int& outX, int& outY) const {
    if (isWalkableTile(tx, ty)) {
        outX = tx;
        outY = ty;
        return true;
    }
    int bestDist = 1000000;
    bool found = false;
    for (int r = 1; r <= 5; ++r) {
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                int nx = tx + dx;
                int ny = ty + dy;
                if (isWalkableTile(nx, ny)) {
                    int dist = std::abs(dx) + std::abs(dy);
                    if (dist < bestDist) {
                        bestDist = dist;
                        outX = nx;
                        outY = ny;
                        found = true;
                    }
                }
            }
        }
        if (found) return true;
    }
    return false;
}

std::vector<std::pair<int, int>> App::computeBfsPath(int startX, int startY, int goalX, int goalY) const {
    std::vector<std::pair<int, int>> path;
    if (!isWalkableTile(startX, startY) || !isWalkableTile(goalX, goalY)) return path;
    if (startX == goalX && startY == goalY) return path;

    const int W = m_map.width;
    const int H = m_map.height;
    const int total = W * H;
    std::vector<int> parent(static_cast<size_t>(total), -1);
    std::vector<uint8_t> visited(static_cast<size_t>(total), 0);

    auto idx = [W](int x, int y) { return y * W + x; };
    std::queue<std::pair<int, int>> q;
    q.emplace(startX, startY);
    visited[static_cast<size_t>(idx(startX, startY))] = 1;

    static constexpr int kDx[4] = {0, 0, -1, 1};
    static constexpr int kDy[4] = {1, -1, 0, 0};

    bool found = false;
    while (!q.empty()) {
        auto [cx, cy] = q.front();
        q.pop();
        if (cx == goalX && cy == goalY) {
            found = true;
            break;
        }
        for (int i = 0; i < 4; ++i) {
            int nx = cx + kDx[i];
            int ny = cy + kDy[i];
            if (!isWalkableTile(nx, ny)) continue;
            int nidx = idx(nx, ny);
            if (visited[static_cast<size_t>(nidx)]) continue;
            visited[static_cast<size_t>(nidx)] = 1;
            parent[static_cast<size_t>(nidx)] = idx(cx, cy);
            q.emplace(nx, ny);
        }
    }

    if (!found) return path;

    int cur = idx(goalX, goalY);
    int startIdx = idx(startX, startY);
    while (cur != startIdx && cur >= 0) {
        int px = cur % W;
        int py = cur / W;
        path.emplace_back(px, py);
        cur = parent[static_cast<size_t>(cur)];
    }
    std::reverse(path.begin(), path.end());
    return path;
}

void App::startWalkTo(int goalX, int goalY, PendingMapAction action) {
    int bfsStartX = m_isWalking ? m_stepTargetTileX : m_petTileX;
    int bfsStartY = m_isWalking ? m_stepTargetTileY : m_petTileY;

    if (bfsStartX == goalX && bfsStartY == goalY) {
        m_walkPath.clear();
        m_pendingAction = action;
        if (!m_isWalking) {
            executePendingMapAction();
        }
        return;
    }

    auto path = computeBfsPath(bfsStartX, bfsStartY, goalX, goalY);
    if (path.empty()) return;

    m_walkPath.clear();
    for (const auto& step : path) {
        m_walkPath.push_back(step);
    }
    m_pendingAction = action;

    if (!m_isWalking && !m_walkPath.empty()) {
        auto next = m_walkPath.front();
        m_walkPath.pop_front();
        m_stepTargetTileX = next.first;
        m_stepTargetTileY = next.second;
        int dx = m_stepTargetTileX - m_petTileX;
        int dy = m_stepTargetTileY - m_petTileY;
        if (std::abs(dx) >= std::abs(dy)) {
            m_petDir = (dx < 0) ? 2 : 3;
        } else {
            m_petDir = (dy < 0) ? 1 : 0;
        }
        m_isWalking = true;
        m_walkStepAccum = 0.0;
    }
}

std::vector<int> App::getShopCatalogIds(int tab, int subTab) const {
    std::vector<std::pair<int, int>> sorted;
    for (const auto& kv : m_items) {
        const ItemDef& it = kv.second;
        if (!it.inShop || it.shopCategory() != tab) continue;
        if (subTab > 0) {
            const int hi = (it.id >> 16) & 0xFFFF;
            if (tab == 0) {
                if (subTab == 1 && hi != 0x010C) continue;
                if (subTab == 2 && hi != 0x010B) continue;
                if (subTab == 3 && hi != 0x010D) continue;
            } else if (tab == 1) {
                if (subTab == 1 && hi != 0x0107) continue;
                if (subTab == 2 && (hi == 0x0100 || hi == 0x0101 || hi == 0x0107 || it.moved == 0)) continue;
                if (subTab == 3 && (hi == 0x0100 || hi == 0x0101 || hi == 0x0107 || it.moved != 0)) continue;
                if (subTab == 4 && hi != 0x0100 && hi != 0x0101) continue;
            } else if (tab == 2) {
                if (subTab == 1 && hi != 0x0108) continue;
                if (subTab == 2 && hi != 0x0109) continue;
                if (subTab == 3 && hi != 0x010A) continue;
            }
        }
        sorted.emplace_back(it.orderIdx, it.id);
    }
    std::sort(sorted.begin(), sorted.end());
    std::vector<int> ids;
    ids.reserve(sorted.size());
    for (const auto& p : sorted) ids.push_back(p.second);
    return ids;
}

std::vector<InventorySlot> App::getFilteredBag(int tab, int subTab) const {
    if (subTab > 0) {
        return getFilteredBagSub(tab, subTab);
    }
    std::vector<InventorySlot> out;
    for (const auto& s : m_inventory) {
        if (s.count <= 0) continue;
        auto it = m_items.find(s.itemId);
        if (it == m_items.end() || it->second.shopCategory() != tab) continue;
        out.push_back(s);
    }
    return out;
}

void App::addInventoryItem(int itemId, int qty) {
    if (itemId == 0 || qty <= 0) return;
    for (auto& s : m_inventory) {
        if (s.itemId == itemId) {
            s.count += qty;
            if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
            return;
        }
    }
    m_inventory.push_back(InventorySlot{itemId, qty});
    if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
}

bool App::removeInventoryItem(int itemId, int qty) {
    if (itemId == 0 || qty <= 0) return false;
    for (size_t i = 0; i < m_inventory.size(); ++i) {
        if (m_inventory[i].itemId == itemId) {
            if (m_inventory[i].count < qty) return false;
            m_inventory[i].count -= qty;
            if (m_inventory[i].count <= 0) {
                m_inventory.erase(m_inventory.begin() + static_cast<std::ptrdiff_t>(i));
            }
            if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
            return true;
        }
    }
    return false;
}

void App::openNpcDialog(const std::string& nameUtf8, const std::string& wordsUtf8, int headPng) {
    m_activeNpcHeadPng = headPng;
    m_activeNpcNameUtf8 = nameUtf8;
    m_activeNpcWordsUtf8 = wordsUtf8.empty() ? std::string("...") : wordsUtf8;
    m_activeNpcHeadTex = (headPng > 0)
                             ? loadTextureFile("icons/" + std::to_string(headPng) + ".png")
                             : nullptr;
    m_npcDialogLines = wrapDialogText(m_activeNpcWordsUtf8, 280, 12, false);
    if (m_npcDialogLines.empty()) {
        m_npcDialogLines.push_back("...");
    }
    m_npcDialogPageStart = 0;
    m_hudOverlay = HudOverlay::NpcDialog;
}

void App::advanceNpcDialog() {
    if (m_npcDialogPageStart + 4 < static_cast<int>(m_npcDialogLines.size())) {
        m_npcDialogPageStart += 4;
    } else {
        closeActiveOverlay();
    }
}

void App::refreshTaskList() {
    m_taskListNames.clear();
    for (int i = 0; i < 100; ++i) {
        std::string v = m_taskDb.queryValue("task" + std::to_string(i));
        if (v.empty()) break;
        m_taskListNames.push_back(v);
    }
    if (m_taskListNames.empty()) {
        m_taskSelectedIdx = 0;
        m_taskListScroll = 0;
        m_taskHintNames.clear();
        m_taskHintSelectedIdx = 0;
        m_taskHintScroll = 0;
        return;
    }
    m_taskSelectedIdx = std::clamp(m_taskSelectedIdx, 0, static_cast<int>(m_taskListNames.size()) - 1);
    int maxScroll = std::max(0, static_cast<int>(m_taskListNames.size()) - 6);
    m_taskListScroll = std::clamp(m_taskListScroll, 0, maxScroll);
    refreshTaskHints();
}

void App::refreshTaskHints() {
    m_taskHintNames.clear();
    m_taskHintSelectedIdx = 0;
    m_taskHintScroll = 0;
    if (m_taskSelectedIdx < 0 || m_taskSelectedIdx >= static_cast<int>(m_taskListNames.size())) return;
    for (int i = 0; i < 100; ++i) {
        std::string key = "task" + std::to_string(m_taskSelectedIdx) + "_hint" + std::to_string(i);
        std::string v = m_taskDb.queryValue(key);
        if (v.empty()) break;
        m_taskHintNames.push_back(v);
    }
}

void App::handleTaskListClick(int lx, int ly) {
    // QPetTaskList.c: close button (286, 6, 20, 20)
    if (hitRect(lx, ly, 286, 6, 20, 20)) {
        closeActiveOverlay();
        return;
    }
    // Left task list (12, 87, 109, 137), lineHeight = 20
    if (hitRect(lx, ly, 12, 87, 109, 137)) {
        int idx = m_taskListScroll + (ly - 87) / 20;
        if (idx >= 0 && idx < static_cast<int>(m_taskListNames.size())) {
            m_taskSelectedIdx = idx;
            refreshTaskHints();
        }
        return;
    }
    // Right hint list (121, 87, 184, 137), lineHeight = 20
    if (hitRect(lx, ly, 121, 87, 184, 137)) {
        int hidx = m_taskHintScroll + (ly - 87) / 20;
        if (hidx >= 0 && hidx < static_cast<int>(m_taskHintNames.size())) {
            m_taskHintSelectedIdx = hidx;
            std::string nwfKey = "task" + std::to_string(m_taskSelectedIdx) + "_hint" +
                                 std::to_string(hidx) + "_nwf";
            std::string nwfName = m_taskDb.queryValue(nwfKey);
            if (!nwfName.empty()) {
                SceneKind ret = m_scene;
                closeActiveOverlay();
                startNwf(nwfName, ret);
            }
        }
        return;
    }
}

void App::renderTaskListOverlay() {
    SDL_Rect full{0, 0, kLogicalW, kLogicalH};
    if (m_taskBgTex) SDL_RenderCopy(m_renderer, m_taskBgTex, nullptr, &full);

    auto drawList = [&](const std::vector<std::string>& items, int x, int y, int w, int h,
                        int scroll, int selIdx) {
        SDL_Rect clip{x, y, w, h};
        SDL_RenderSetClipRect(m_renderer, &clip);
        int visible = h / 20 + 1;
        for (int row = 0; row < visible; ++row) {
            int idx = scroll + row;
            if (idx < 0 || idx >= static_cast<int>(items.size())) break;
            int ry = y + row * 20;
            bool selected = (idx == selIdx);
            if (selected) {
                SDL_SetRenderDrawColor(m_renderer, 8, 2, 2, 255);
                SDL_Rect bg{x, ry, w, 20};
                SDL_RenderFillRect(m_renderer, &bg);
            }
            SDL_Color col = selected ? SDL_Color{255, 254, 203, 255} : SDL_Color{255, 250, 0, 255};
            m_text.drawText(m_renderer, items[static_cast<size_t>(idx)], x + 4, ry + 3, 12, col, false, w - 8, false);
        }
        SDL_RenderSetClipRect(m_renderer, nullptr);
    };

    drawList(m_taskListNames, 12, 87, 109, 137, m_taskListScroll, m_taskSelectedIdx);
    drawList(m_taskHintNames, 121, 87, 184, 137, m_taskHintScroll, m_taskHintSelectedIdx);
}

void App::openBackpack(int tab, int replaceHomeIdx) {
    m_homeReplaceItemIdx = replaceHomeIdx;
    m_backpackTab = (replaceHomeIdx >= 0) ? 1 : std::clamp(tab, 0, 2);
    m_backpackSubTab = 0;
    m_backpackDropdownTab = -1;
    m_backpackPage = 0;
    m_backpackSelectedSlot = 0;
    m_backpackModal = BackpackModal::None;
    m_backpackModalItemId = 0;
    m_backpackEquipSlot = -1;
    m_backpackModalMsgUtf8.clear();
    m_hudOverlay = HudOverlay::Backpack;
}

std::vector<InventorySlot> App::getFilteredBagSub(int tab, int subTab, int replacePosFilter) const {
    if (subTab == 0 && replacePosFilter < 0) {
        return getFilteredBag(tab);
    }
    std::vector<InventorySlot> out;
    for (const auto& s : m_inventory) {
        if (s.count <= 0) continue;
        auto it = m_items.find(s.itemId);
        if (it == m_items.end() || it->second.shopCategory() != tab) continue;
        const int hi = (s.itemId >> 16) & 0xFFFF;
        if (replacePosFilter >= 0 && hi == 0x0107) {
            continue; // Cannot replace room furniture/wallpaper/door with pet primp
        }
        if (tab == 0 && subTab > 0) {
            if (subTab == 1 && hi != 0x010C) continue;
            if (subTab == 2 && hi != 0x010B) continue;
            if (subTab == 3 && hi != 0x010D) continue;
        } else if (tab == 1 && subTab > 0) {
            if (subTab == 1 && hi != 0x0107) continue;
            if (subTab == 2 && (hi == 0x0100 || hi == 0x0101 || hi == 0x0107 || it->second.moved == 0)) continue;
            if (subTab == 3 && (hi == 0x0100 || hi == 0x0101 || hi == 0x0107 || it->second.moved != 0)) continue;
            if (subTab == 4 && hi != 0x0100 && hi != 0x0101) continue;
        } else if (tab == 2 && subTab > 0) {
            if (subTab == 1 && hi != 0x0108) continue;
            if (subTab == 2 && hi != 0x0109) continue;
            if (subTab == 3 && hi != 0x010A) continue;
        }
        out.push_back(s);
    }
    return out;
}

void App::applyEquipStats(const ItemDef& item, int sign) {
    m_petStrength = std::max(0, m_petStrength + sign * item.strong);
    m_petWisdom = std::max(0, m_petWisdom + sign * item.brains);
    m_petAgility = std::max(0, m_petAgility + sign * item.charm);
    m_petMaxEnergy = std::max(1, m_petMaxEnergy + sign * item.bloodMax);
    m_petEnergy = std::clamp(m_petEnergy, 0, m_petMaxEnergy);
    m_petDear = std::clamp(m_petDear + sign * item.dear, 0, m_petMaxDear);
}

bool App::unequipSlot(int slotIdx) {
    if (slotIdx < 0 || slotIdx >= 5) return false;
    int itemId = m_equippedArms[static_cast<size_t>(slotIdx)];
    if (itemId == 0) return false;
    auto it = m_items.find(itemId);
    if (it != m_items.end()) {
        applyEquipStats(it->second, -1);
    }
    m_equippedArms[static_cast<size_t>(slotIdx)] = 0;
    addInventoryItem(itemId, 1);
    if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
    return true;
}

bool App::useBackpackItem(int itemId) {
    auto it = m_items.find(itemId);
    if (it == m_items.end()) return false;
    const ItemDef& item = it->second;
    const int hi = (itemId >> 16) & 0xFFFF;

    // Consumables (0x010B, 0x010C, 0x010D)
    if (hi >= 0x010B && hi <= 0x010D) {
        if (hi == 0x010D && itemId == 0x010D0001) {
            if (m_scene == SceneKind::HomeRoom) {
                m_backpackModal = BackpackModal::BoxError;
                m_backpackModalMsgUtf8 = "宠物已经在家中！";
                return false;
            }
            if (!removeInventoryItem(itemId, 1)) return false;
            closeActiveOverlay();
            enterHome(1, 55, 222);
            if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
            return true;
        }

        if (item.addWhat == 6) {
            if (m_petHunger >= m_petMaxHunger) {
                m_backpackModal = BackpackModal::FoodVeryFull;
                return false;
            }
            int eff = item.efficacy;
            m_petHunger = std::min(m_petMaxHunger, m_petHunger + eff);
            m_petMood = std::clamp(m_petMood + item.addMood, 0, m_petMaxMood);
            if (!removeInventoryItem(itemId, 1)) return false;
            if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
            if (m_petHunger >= m_petMaxHunger) {
                m_backpackModal = BackpackModal::FoodFull;
            } else {
                m_backpackModal = BackpackModal::BoxError;
                m_backpackModalMsgUtf8 = "饥饿 +" + std::to_string(eff);
            }
            return true;
        }

        int eff = item.efficacy;
        std::string msg;
        switch (item.addWhat) {
        case 1:
            m_playerGold += eff;
            msg = "金币 +" + std::to_string(eff);
            break;
        case 2:
            m_petExp += eff;
            checkAndApplyPetUpgrade();
            msg = "经验 +" + std::to_string(eff);
            break;
        case 3:
            m_petMood = std::clamp(m_petMood + eff, 0, m_petMaxMood);
            msg = "心情 +" + std::to_string(eff);
            break;
        case 4:
            m_petCleanness = std::clamp(m_petCleanness + eff, 0, m_petMaxCleanness);
            msg = "清洁 +" + std::to_string(eff);
            break;
        case 5:
            m_petEnergy = std::clamp(m_petEnergy + eff, 0, m_petMaxEnergy);
            msg = "体力 +" + std::to_string(eff);
            break;
        case 7:
            m_petDear = std::clamp(m_petDear + eff, 0, m_petMaxDear);
            msg = "亲密 +" + std::to_string(eff);
            break;
        case 8:
            m_petWisdom += eff;
            msg = "智力 +" + std::to_string(eff);
            break;
        case 9:
            m_petAgility += eff;
            msg = "魅力 +" + std::to_string(eff);
            break;
        case 10:
            m_petStrength += eff;
            msg = "武力 +" + std::to_string(eff);
            break;
        default:
            break;
        }
        if (item.addWhat != 3 && item.addMood != 0) {
            m_petMood = std::clamp(m_petMood + item.addMood, 0, m_petMaxMood);
        }
        if (!removeInventoryItem(itemId, 1)) return false;
        if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
        if (!msg.empty()) {
            m_backpackModal = BackpackModal::BoxError;
            m_backpackModalMsgUtf8 = msg;
        }
        return true;
    }

    // Equipment (0x0108..0x010A) & Primp (0x0107)
    if ((hi >= 0x0108 && hi <= 0x010A) || hi == 0x0107) {
        if (m_petLevel < item.levelLimit) {
            m_backpackModal = BackpackModal::ByeError;
            return false;
        }
        int slot = -1;
        if (hi == 0x0108) slot = 0;
        else if (hi == 0x0109) slot = 1;
        else if (hi == 0x010A) slot = 2;
        else if (hi == 0x0107) slot = (item.position == 2) ? 4 : 3;
        if (slot < 0 || slot >= 5) return false;

        int oldId = m_equippedArms[static_cast<size_t>(slot)];
        if (oldId != 0) {
            auto oit = m_items.find(oldId);
            if (oit != m_items.end()) {
                applyEquipStats(oit->second, -1);
            }
            addInventoryItem(oldId, 1);
        }
        if (!removeInventoryItem(itemId, 1)) return false;
        m_equippedArms[static_cast<size_t>(slot)] = itemId;
        applyEquipStats(item, +1);
        if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
        return true;
    }

    // Decorations (0x0100..0x0106, 0x010F)
    if ((hi >= 0x0100 && hi <= 0x0106) || hi == 0x010F) {
        if (m_scene != SceneKind::HomeRoom) {
            m_backpackModal = BackpackModal::BoxError;
            m_backpackModalMsgUtf8 = "请回到家中装饰！";
            return false;
        }
        if (m_homeReplaceItemIdx >= 0) {
            return homeReplaceDecoration(m_homeReplaceItemIdx, itemId);
        }
        return homeAddDecoration(itemId);
    }

    return false;
}

void App::handleBackpackClick(int lx, int ly) {
    if (m_homeTipOpen) {
        if (hitRect(lx, ly, 229, 79, 20, 20) || true) {
            m_homeTipOpen = false;
        }
        return;
    }

    // 1. Active backpack sub-modal consumes clicks
    if (m_backpackModal != BackpackModal::None) {
        if (m_backpackModal == BackpackModal::BoxError ||
            m_backpackModal == BackpackModal::ByeError ||
            m_backpackModal == BackpackModal::FoodFull ||
            m_backpackModal == BackpackModal::FoodVeryFull) {
            m_backpackModal = BackpackModal::None;
            return;
        }
        if (m_backpackModal == BackpackModal::EquipInfo) {
            if (hitRect(lx, ly, 176, 180, 42, 20)) {
                unequipSlot(m_backpackEquipSlot);
                m_backpackModal = BackpackModal::None;
            } else if (hitRect(lx, ly, 219, 180, 42, 20)) {
                m_backpackModal = BackpackModal::None;
            }
            return;
        }
        if (m_backpackModal == BackpackModal::UseConfirm ||
            m_backpackModal == BackpackModal::DecorateConfirm) {
            if (hitRect(lx, ly, 211, 202, 42, 20)) {
                int id = m_backpackModalItemId;
                m_backpackModal = BackpackModal::None;
                useBackpackItem(id);
            } else if (hitRect(lx, ly, 254, 202, 42, 20)) {
                m_backpackModal = BackpackModal::None;
            }
            return;
        }
    }

    // 2. Active dropdown menu consumes clicks
    if (m_backpackDropdownTab >= 0) {
        bool handled = false;
        if (m_backpackDropdownTab == 0 && hitRect(lx, ly, 176, 51, 39, 54)) {
            int row = (ly - 51) / 18 + 1;
            m_backpackTab = 0;
            m_backpackSubTab = std::clamp(row, 1, 3);
            m_backpackPage = 0;
            m_backpackSelectedSlot = 0;
            handled = true;
        } else if (m_backpackDropdownTab == 1 && hitRect(lx, ly, 214, 51, 39, 72)) {
            int row = (ly - 51) / 18 + 1;
            m_backpackTab = 1;
            m_backpackSubTab = std::clamp(row, 1, 4);
            m_backpackPage = 0;
            m_backpackSelectedSlot = 0;
            handled = true;
        } else if (m_backpackDropdownTab == 2 && hitRect(lx, ly, 253, 51, 39, 54)) {
            int row = (ly - 51) / 18 + 1;
            m_backpackTab = 2;
            m_backpackSubTab = std::clamp(row, 1, 3);
            m_backpackPage = 0;
            m_backpackSelectedSlot = 0;
            handled = true;
        }
        m_backpackDropdownTab = -1;
        if (handled) return;
    }

    // 3. Close & Help top-right buttons
    if (hitRect(lx, ly, 285, 5, 20, 20)) {
        closeActiveOverlay();
        return;
    }
    if (hitRect(lx, ly, 263, 5, 20, 20)) {
        openHelpPopup("[宠物背包]");
        return;
    }

    // 4. Bottom Status / Shape & 5 Equipped slots (disabled in Home Replace mode)
    if (m_homeReplaceItemIdx < 0) {
        if (hitRect(lx, ly, 166, 209, 62, 26)) {
            m_hudOverlay = HudOverlay::PetStatus;
            return;
        }
        if (hitRect(lx, ly, 239, 209, 62, 26)) {
            m_hudOverlay = HudOverlay::PetStatus;
            m_statusShapeOpen = true;
            m_statusShapeIdx = petPortraitStage();
            return;
        }
        static constexpr std::array<SDL_Rect, 5> kEquipSlotRects = {{
            {10, 8, 38, 38},
            {58, 8, 38, 38},
            {106, 8, 38, 38},
            {10, 192, 38, 38},
            {106, 192, 38, 38},
        }};
        for (int s = 0; s < 5; ++s) {
            const auto& r = kEquipSlotRects[static_cast<size_t>(s)];
            if (hitRect(lx, ly, r.x, r.y, r.w, r.h)) {
                if (m_equippedArms[static_cast<size_t>(s)] != 0) {
                    m_backpackEquipSlot = s;
                    m_backpackModal = BackpackModal::EquipInfo;
                }
                return;
            }
        }
    }

    // 5. Category tabs (disabled in Home Replace mode)
    if (m_homeReplaceItemIdx < 0) {
        const int tabXs[3] = {177, 215, 253};
        for (int t = 0; t < 3; ++t) {
            if (hitRect(lx, ly, tabXs[t], 34, 37, 17)) {
                if (m_backpackDropdownTab == t) {
                    m_backpackDropdownTab = -1;
                } else {
                    m_backpackDropdownTab = t;
                }
                if (m_backpackTab != t) {
                    m_backpackTab = t;
                    m_backpackSubTab = 0;
                    m_backpackPage = 0;
                    m_backpackSelectedSlot = 0;
                }
                return;
            }
        }
    }

    // 6. Pagination arrows
    if (hitRect(lx, ly, 256, 181, 20, 20)) {
        if (m_backpackPage > 0) --m_backpackPage;
        return;
    }
    if (hitRect(lx, ly, 283, 181, 20, 20)) {
        auto bagSlots = getFilteredBagSub(m_backpackTab, m_backpackSubTab);
        int maxPage = std::max(0, (static_cast<int>(bagSlots.size()) - 1) / 9);
        if (m_backpackPage < maxPage) ++m_backpackPage;
        return;
    }

    // 7. 3x3 item grid
    auto bagSlots = getFilteredBagSub(m_backpackTab, m_backpackSubTab);
    int maxPage = std::max(0, (static_cast<int>(bagSlots.size()) - 1) / 9);
    m_backpackPage = std::clamp(m_backpackPage, 0, maxPage);
    int startIdx = m_backpackPage * 9;
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            if (hitRect(lx, ly, 173 + c * 41, 55 + r * 41, 42, 42)) {
                int slot = r * 3 + c;
                m_backpackSelectedSlot = slot;
                size_t idx = static_cast<size_t>(startIdx + slot);
                if (idx < bagSlots.size()) {
                    int itemId = bagSlots[idx].itemId;
                    int hi = (itemId >> 16) & 0xFFFF;
                    m_backpackModalItemId = itemId;
                    if ((hi >= 0x0100 && hi <= 0x0106) || hi == 0x010F) {
                        m_backpackModal = BackpackModal::DecorateConfirm;
                    } else {
                        m_backpackModal = BackpackModal::UseConfirm;
                    }
                }
                return;
            }
        }
    }
}

void App::renderBackpackOverlay() {
    SDL_Rect full{0, 0, kLogicalW, kLogicalH};
    if (m_backpackBackTex) SDL_RenderCopy(m_renderer, m_backpackBackTex, nullptr, &full);
    if (SDL_Texture* ht = loadTextureFile("icons/backpack/button/hellp_up.png")) {
        SDL_Rect r{263, 5, 20, 20};
        SDL_RenderCopy(m_renderer, ht, nullptr, &r);
    }
    if (SDL_Texture* ct = loadTextureFile("icons/backpack/button/close_up.png")) {
        SDL_Rect r{285, 5, 20, 20};
        SDL_RenderCopy(m_renderer, ct, nullptr, &r);
    }
    bool replaceMode = (m_homeReplaceItemIdx >= 0);
    if (SDL_Texture* ft = loadTextureFile(replaceMode ? "icons/backpack/button/fettle_wu.png"
                                                      : "icons/backpack/button/fettle_up.png")) {
        SDL_Rect r{166, 209, 62, 26};
        SDL_RenderCopy(m_renderer, ft, nullptr, &r);
    }
    if (SDL_Texture* st = loadTextureFile(replaceMode ? "icons/backpack/button/configuration_wu.png"
                                                      : "icons/backpack/button/configuration_up.png")) {
        SDL_Rect r{239, 209, 62, 26};
        SDL_RenderCopy(m_renderer, st, nullptr, &r);
    }

    const char* upTabs[3] = {
        replaceMode ? "icons/backpack/button/consume_heng_wu.png" : "icons/backpack/button/consume_heng_up.png",
        replaceMode ? "icons/backpack/button/decorate_heng_wu.png" : "icons/backpack/button/decorate_heng_up.png",
        replaceMode ? "icons/backpack/button/equip_heng_wu.png" : "icons/backpack/button/equip_heng_up.png",
    };
    const char* dnTabs[3] = {
        "icons/backpack/button/consume_heng_down.png",
        replaceMode ? "icons/backpack/button/decorate_heng_wu.png" : "icons/backpack/button/decorate_heng_down.png",
        "icons/backpack/button/equip_heng_down.png",
    };
    const int tabXs[3] = {177, 215, 253};
    for (int t = 0; t < 3; ++t) {
        if (SDL_Texture* tt = loadTextureFile((m_backpackTab == t) ? dnTabs[t] : upTabs[t])) {
            SDL_Rect r{tabXs[t], 34, 37, 17};
            SDL_RenderCopy(m_renderer, tt, nullptr, &r);
        }
    }

    // 5 equipped slots on left (Back_Variety.c:838-867)
    static constexpr std::array<std::pair<int, int>, 5> kEquipDrawPos = {{
        {9, 7}, {57, 7}, {105, 7}, {9, 191}, {105, 191}
    }};
    for (int s = 0; s < 5; ++s) {
        int id = m_equippedArms[static_cast<size_t>(s)];
        if (id == 0) continue;
        auto it = m_items.find(id);
        if (it == m_items.end()) continue;
        int iw = 36, ih = 36;
        if (SDL_Texture* tex = getItemIconTexture(it->second, &iw, &ih)) {
            iw = std::min(38, iw);
            ih = std::min(38, ih);
            SDL_Rect dst{kEquipDrawPos[static_cast<size_t>(s)].first + (38 - iw) / 2,
                         kEquipDrawPos[static_cast<size_t>(s)].second + (38 - ih) / 2, iw, ih};
            SDL_RenderCopy(m_renderer, tex, nullptr, &dst);
        }
    }

    // Left pet portrait (Back_Variety.c:770)
    std::string portraitRel =
        "icons/portrait/pet" + std::to_string(std::clamp(m_petSpecies, 1, 3)) +
        "_level_" + std::to_string(petPortraitStage()) + ".png";
    int pw = 0, ph = 0;
    if (SDL_Texture* ptex = loadTextureFile(portraitRel, &pw, &ph)) {
        if (pw > 0 && ph > 0) {
            double scale = std::min(132.0 / pw, 120.0 / ph);
            int dw = std::max(1, static_cast<int>(std::round(pw * scale)));
            int dh = std::max(1, static_cast<int>(std::round(ph * scale)));
            SDL_Rect pdst{12 + (132 - dw) / 2, 60 + (120 - dh) / 2, dw, dh};
            SDL_RenderCopy(m_renderer, ptex, nullptr, &pdst);
        }
    }

    // 3x3 grid
    auto bagSlots = getFilteredBagSub(m_backpackTab, m_backpackSubTab);
    int maxPage = std::max(0, (static_cast<int>(bagSlots.size()) - 1) / 9);
    m_backpackPage = std::clamp(m_backpackPage, 0, maxPage);
    int startIdx = m_backpackPage * 9;

    for (int slot = 0; slot < 9; ++slot) {
        int r = slot / 3;
        int c = slot % 3;
        int sx = 173 + c * 41;
        int sy = 55 + r * 41;
        size_t idx = static_cast<size_t>(startIdx + slot);
        if (idx < bagSlots.size()) {
            const auto& bs = bagSlots[idx];
            auto it = m_items.find(bs.itemId);
            if (it != m_items.end()) {
                int iw = 32, ih = 32;
                if (SDL_Texture* iconTex = getItemIconTexture(it->second, &iw, &ih)) {
                    iw = std::min(36, iw);
                    ih = std::min(36, ih);
                    SDL_Rect idst{sx + (42 - iw) / 2, sy + (42 - ih) / 2, iw, ih};
                    SDL_RenderCopy(m_renderer, iconTex, nullptr, &idst);
                } else {
                    m_text.drawText(m_renderer, it->second.nameUtf8, sx + 2, sy + 14, 10,
                                    SDL_Color{255, 255, 255, 255}, false, 38, false);
                }
            }
            m_text.drawText(m_renderer, std::to_string(bs.count), sx + 31, sy + 28, 10,
                            SDL_Color{255, 240, 120, 255}, true, 0, true);
        }
        if (slot == m_backpackSelectedSlot && m_backpackBoxTex) {
            SDL_Rect bdst{sx, sy, 42, 42};
            SDL_RenderCopy(m_renderer, m_backpackBoxTex, nullptr, &bdst);
        }
    }

    int totalCount = 0;
    for (const auto& s : m_inventory) totalCount += std::max(0, s.count);
    m_text.drawText(m_renderer, std::to_string(totalCount), 202, 9, 11,
                    SDL_Color{255, 240, 140, 255}, true, 0, false);
    m_text.drawText(m_renderer, std::to_string(m_playerGold), 186, 187, 12,
                    SDL_Color{255, 228, 84, 255}, true, 0, false);

    if (SDL_Texture* lt = loadTextureFile("icons/backpack/button/left_up.png")) {
        SDL_Rect r{256, 181, 20, 20};
        SDL_RenderCopy(m_renderer, lt, nullptr, &r);
    }
    if (SDL_Texture* rt = loadTextureFile("icons/backpack/button/right_up.png")) {
        SDL_Rect r{283, 181, 20, 20};
        SDL_RenderCopy(m_renderer, rt, nullptr, &r);
    }

    // Category dropdown menu (Back_ButtonArea.c:279-287)
    if (m_backpackDropdownTab >= 0) {
        const char* bgPath = (m_backpackDropdownTab == 0) ? "icons/backpack/button/button_s2.png"
                           : (m_backpackDropdownTab == 1) ? "icons/backpack/button/button_s1.png"
                                                          : "icons/backpack/button/button_s3.png";
        int dx = (m_backpackDropdownTab == 0) ? 176 : (m_backpackDropdownTab == 1 ? 214 : 253);
        int dw = 39;
        int dh = (m_backpackDropdownTab == 1) ? 72 : 54;
        if (SDL_Texture* dt = loadTextureFile(bgPath, &dw, &dh)) {
            SDL_Rect dr{dx, 51, dw, dh};
            SDL_RenderCopy(m_renderer, dt, nullptr, &dr);
        }
        if (m_backpackTab == m_backpackDropdownTab && m_backpackSubTab > 0) {
            const char* hlPath = nullptr;
            if (m_backpackTab == 0) {
                if (m_backpackSubTab == 1) hlPath = "icons/backpack/button/food_down.png";
                else if (m_backpackSubTab == 2) hlPath = "icons/backpack/button/cleanliness_down.png";
                else if (m_backpackSubTab == 3) hlPath = "icons/backpack/button/teshu_down.png";
            } else if (m_backpackTab == 1) {
                if (m_backpackSubTab == 1) hlPath = "icons/backpack/button/headdress_down.png";
                else if (m_backpackSubTab == 2) hlPath = "icons/backpack/button/amusement_down.png";
                else if (m_backpackSubTab == 3) hlPath = "icons/backpack/button/furniture_down.png";
                else if (m_backpackSubTab == 4) hlPath = "icons/backpack/button/fitment_down.png";
            } else if (m_backpackTab == 2) {
                if (m_backpackSubTab == 1) hlPath = "icons/backpack/button/arms_down.png";
                else if (m_backpackSubTab == 2) hlPath = "icons/backpack/button/nurse_down.png";
                else if (m_backpackSubTab == 3) hlPath = "icons/backpack/button/trump_down.png";
            }
            if (hlPath) {
                int hw = 39, hh = 18;
                if (SDL_Texture* ht = loadTextureFile(hlPath, &hw, &hh)) {
                    SDL_Rect hr{dx, 51 + (m_backpackSubTab - 1) * 18, hw, hh};
                    SDL_RenderCopy(m_renderer, ht, nullptr, &hr);
                }
            }
        }
    }

    // Active sub-modal overlay
    if (m_backpackModal == BackpackModal::EquipInfo) {
        if (SDL_Texture* bg = loadTextureFile("icons/backpack/button/infor.png")) {
            SDL_RenderCopy(m_renderer, bg, nullptr, &full);
        }
        if (m_backpackEquipSlot >= 0 && m_backpackEquipSlot < 5) {
            int eqId = m_equippedArms[static_cast<size_t>(m_backpackEquipSlot)];
            auto it = m_items.find(eqId);
            if (it != m_items.end()) {
                int iw = 36, ih = 36;
                if (SDL_Texture* itex = getItemIconTexture(it->second, &iw, &ih)) {
                    SDL_Rect idst{62, 53, iw, ih};
                    SDL_RenderCopy(m_renderer, itex, nullptr, &idst);
                }
                const int hi = (eqId >> 16) & 0xFFFF;
                if (hi != 0x0107) {
                    if (it->second.strong != 0) {
                        m_text.drawText(m_renderer, std::to_string(it->second.strong), 99, 100, 12,
                                        SDL_Color{255, 255, 0, 255}, true, 0, false);
                    }
                    if (it->second.brains != 0) {
                        m_text.drawText(m_renderer, std::to_string(it->second.brains), 99, 120, 12,
                                        SDL_Color{255, 255, 0, 255}, true, 0, false);
                    }
                }
                m_text.drawText(m_renderer, std::to_string(it->second.levelLimit), 99, 181, 12,
                                SDL_Color{255, 255, 0, 255}, true, 0, false);
                m_text.drawText(m_renderer, it->second.bewriteUtf8, 167, 63, 11,
                                SDL_Color{255, 255, 0, 255}, false, 108, false);
            }
        }
        if (SDL_Texture* dt = loadTextureFile("icons/backpack/button/infor_debus_up.png")) {
            SDL_Rect r{176, 180, 42, 20};
            SDL_RenderCopy(m_renderer, dt, nullptr, &r);
        }
        if (SDL_Texture* ct = loadTextureFile("icons/backpack/button/infor_close_up.png")) {
            SDL_Rect r{219, 180, 42, 20};
            SDL_RenderCopy(m_renderer, ct, nullptr, &r);
        }
    } else if (m_backpackModal == BackpackModal::UseConfirm ||
               m_backpackModal == BackpackModal::DecorateConfirm) {
        const char* bgPath = (m_backpackModal == BackpackModal::DecorateConfirm)
                                 ? "icons/backpack/backdrop_zx.png"
                                 : "icons/backpack/ress_use.png";
        if (SDL_Texture* bg = loadTextureFile(bgPath)) {
            SDL_RenderCopy(m_renderer, bg, nullptr, &full);
        }
        if (m_backpackModal == BackpackModal::UseConfirm && m_petFrames[0][0]) {
            SDL_Rect pdst{57, 30, m_petFrameW, m_petFrameH};
            SDL_RenderCopy(m_renderer, m_petFrames[0][0], nullptr, &pdst);
        }
        auto it = m_items.find(m_backpackModalItemId);
        if (it != m_items.end()) {
            const ItemDef& item = it->second;
            int iw = 36, ih = 36;
            if (SDL_Texture* itex = getItemIconTexture(item, &iw, &ih)) {
                SDL_Rect idst{166, 30, iw, ih};
                SDL_RenderCopy(m_renderer, itex, nullptr, &idst);
            }
            m_text.drawText(m_renderer, item.nameUtf8, 216, 45, 12, SDL_Color{255, 255, 0, 255}, true, 80, false);

            if (m_backpackModal == BackpackModal::UseConfirm) {
                const int hi = (item.id >> 16) & 0xFFFF;
                int rowOff = 0;
                auto drawStatRow = [&](const char* label, int curVal, const std::string& deltaStr,
                                       const std::string& itemValStr) {
                    int ry = 84 + rowOff;
                    m_text.drawText(m_renderer, label, 37, ry, 11, SDL_Color{255, 255, 0, 255}, true, 0, false);
                    m_text.drawText(m_renderer, std::to_string(curVal), 76, ry, 11, SDL_Color{255, 255, 0, 255}, true, 0, false);
                    if (!deltaStr.empty()) {
                        m_text.drawText(m_renderer, deltaStr, 104, ry, 11, SDL_Color{255, 255, 0, 255}, true, 0, false);
                    }
                    m_text.drawText(m_renderer, label, 167, ry, 11, SDL_Color{255, 255, 0, 255}, true, 0, false);
                    m_text.drawText(m_renderer, itemValStr, 204, ry, 11, SDL_Color{255, 255, 0, 255}, true, 0, false);
                    rowOff += 20;
                };
                if (hi >= 0x010B && hi <= 0x010D) {
                    if (item.efficacy != 0) {
                        const char* labels[11] = {nullptr, "金币:", "经验:", "心情:", "清洁:", "体力:",
                                                  "饥饿:", "亲密:", "智力:", "魅力:", "武力:"};
                        int curVals[11] = {0, m_playerGold, m_petExp, m_petMood, m_petCleanness,
                                           m_petEnergy, m_petHunger, m_petDear, m_petWisdom, m_petAgility, m_petStrength};
                        if (item.addWhat >= 1 && item.addWhat <= 10) {
                            std::string d = "+" + std::to_string(item.efficacy);
                            drawStatRow(labels[item.addWhat], curVals[item.addWhat], d, d);
                        }
                    }
                    if (item.addMood != 0) {
                        std::string d = "+" + std::to_string(item.addMood);
                        drawStatRow("心情:", m_petMood, d, d);
                    }
                    if (item.levelLimit != 0) {
                        drawStatRow("等级:", m_petLevel, "", std::to_string(item.levelLimit));
                    }
                } else if (hi >= 0x0108 && hi <= 0x010A) {
                    int eqSlot = (hi == 0x0108) ? 0 : (hi == 0x0109 ? 1 : 2);
                    int oldId = m_equippedArms[static_cast<size_t>(eqSlot)];
                    const ItemDef* oldDef = nullptr;
                    if (oldId != 0) {
                        auto oit = m_items.find(oldId);
                        if (oit != m_items.end()) oldDef = &oit->second;
                    }
                    auto fmtDelta = [](int newV, int oldV) {
                        int d = newV - oldV;
                        return (d >= 0) ? ("+" + std::to_string(d)) : std::to_string(d);
                    };
                    int oldS = oldDef ? oldDef->strong : 0;
                    int oldB = oldDef ? oldDef->brains : 0;
                    int oldC = oldDef ? oldDef->charm : 0;
                    if (item.strong != 0 || oldS != 0) {
                        drawStatRow("武力:", m_petStrength, fmtDelta(item.strong, oldS), "+" + std::to_string(item.strong));
                    }
                    if (item.brains != 0 || oldB != 0) {
                        drawStatRow("智力:", m_petWisdom, fmtDelta(item.brains, oldB), "+" + std::to_string(item.brains));
                    }
                    if (item.charm != 0 || oldC != 0) {
                        drawStatRow("魅力:", m_petAgility, fmtDelta(item.charm, oldC), "+" + std::to_string(item.charm));
                    }
                    if (item.levelLimit != 0) {
                        drawStatRow("等级:", m_petLevel, "", std::to_string(item.levelLimit));
                    }
                } else if (hi == 0x0107 && item.levelLimit != 0) {
                    drawStatRow("等级:", m_petLevel, "", std::to_string(item.levelLimit));
                }
            }
        }
        if (SDL_Texture* yt = loadTextureFile("icons/backpack/button/use_yes_up.png")) {
            SDL_Rect r{211, 202, 42, 20};
            SDL_RenderCopy(m_renderer, yt, nullptr, &r);
        }
        if (SDL_Texture* nt = loadTextureFile("icons/backpack/button/use_no_up.png")) {
            SDL_Rect r{254, 202, 42, 20};
            SDL_RenderCopy(m_renderer, nt, nullptr, &r);
        }
    } else if (m_backpackModal == BackpackModal::BoxError) {
        if (SDL_Texture* bt = loadTextureFile("icons/backpack/box_error.png")) {
            SDL_RenderCopy(m_renderer, bt, nullptr, &full);
        }
        m_text.drawText(m_renderer, m_backpackModalMsgUtf8, 158, 122, 12,
                        SDL_Color{255, 255, 255, 255}, true, 160, true);
        if (SDL_Texture* ct = loadTextureFile("icons/backpack/button/close_up.png")) {
            SDL_Rect r{229, 79, 20, 20};
            SDL_RenderCopy(m_renderer, ct, nullptr, &r);
        }
    } else if (m_backpackModal == BackpackModal::ByeError ||
               m_backpackModal == BackpackModal::FoodFull ||
               m_backpackModal == BackpackModal::FoodVeryFull) {
        const char* p = (m_backpackModal == BackpackModal::ByeError)
                            ? "icons/backpack/bye_error.png"
                            : (m_backpackModal == BackpackModal::FoodFull
                                   ? "icons/backpack/food_full.png"
                                   : "icons/backpack/food_veryfull.png");
        if (SDL_Texture* bt = loadTextureFile(p)) {
            SDL_RenderCopy(m_renderer, bt, nullptr, &full);
        }
        if (SDL_Texture* ct = loadTextureFile("icons/backpack/button/close_up.png")) {
            SDL_Rect r{229, 79, 20, 20};
            SDL_RenderCopy(m_renderer, ct, nullptr, &r);
        }
    }

    if (m_homeTipOpen) {
        int tw = 200, th = 100;
        if (m_tipBlankTex) {
            SDL_QueryTexture(m_tipBlankTex, nullptr, nullptr, &tw, &th);
            SDL_Rect dst{(kLogicalW - tw) / 2, (kLogicalH - th) / 2, tw, th};
            SDL_RenderCopy(m_renderer, m_tipBlankTex, nullptr, &dst);
        }
        for (size_t i = 0; i < m_homeTipLines.size(); ++i) {
            m_text.drawText(m_renderer, m_homeTipLines[i], 160, 114 + static_cast<int>(i) * 16, 12,
                            SDL_Color{255, 255, 255, 255}, true, 0, true);
        }
        if (m_tipCloseOriginTex) {
            SDL_Rect cdst{229, 79, 20, 20};
            SDL_RenderCopy(m_renderer, m_tipCloseOriginTex, nullptr, &cdst);
        }
    }
}

void App::openShop() {
    m_shopStage = ShopStage::Greeting;
    m_shopTab = 0;
    m_shopSubTab = 0;
    m_shopDropdownTab = -1;
    m_shopCatalogRow = 0;
    m_shopBagRow = 0;
    m_shopScrollDragSide = -1;
    m_shopSelectIsBag = false;
    m_shopSelectedItemId = 0;
    m_shopBuyQty = 1;
    m_shopInfoTimer = 0.0;
    m_shopFeedbackUtf8.clear();
    m_hudOverlay = HudOverlay::ShopPreview;
}

void App::openHospital() {
    m_hospitalStage = HospitalStage::Standing;
    m_hospitalTier = 0;
    m_hudOverlay = HudOverlay::HospitalPreview;
    playBgm(kHospitalBgm);
}

bool App::isNursePixelHit(int lx, int ly) const {
    if (lx < 0 || lx >= kLogicalW || ly < 0 || ly >= kLogicalH) return false;
    if (m_nurseAlphaMask.size() == static_cast<size_t>(kLogicalW * kLogicalH)) {
        return m_nurseAlphaMask[static_cast<size_t>(ly * kLogicalW + lx)] > 0x80;
    }
    return hitRect(lx, ly, 181, 41, 78, 185);
}

std::string App::resolveDictPath(const std::string& libRelPath) const {
    if (libRelPath.empty()) return assetUsrDiskPath("dict.bin");
    std::filesystem::path p = fsFromUtf8(libRelPath);
    if (p.is_absolute()) return libRelPath;
    return assetUsrDiskPath(libRelPath);
}

bool App::switchActiveTextbook(const std::string& libRelPath) {
    std::string fullPath = resolveDictPath(libRelPath);
    CwjlDict nextDict;
    if (!nextDict.load(fullPath)) return false;

    if (m_dict.isLoaded() && m_hasLoadedPet && !m_opts.smokeTest) {
        SaveManager::saveLsrFile(saveDir(), static_cast<int>(m_dict.maxWordId()), m_lsrWordStates, m_activeLibRelPath);
    }

    m_dict = std::move(nextDict);
    m_activeLibRelPath = libRelPath;

    int foundId = 0;
    for (size_t i = 0; i < m_nsrState.libPaths.size(); ++i) {
        if (m_nsrState.libPaths[i] == libRelPath) {
            foundId = static_cast<int>(i) + 1;
            break;
        }
    }
    if (foundId == 0) {
        m_nsrState.libPaths.push_back(libRelPath);
        foundId = static_cast<int>(m_nsrState.libPaths.size());
    }
    m_nsrState.defaultLibId = foundId;

    SaveManager::loadLsrFile(saveDir(), static_cast<int>(m_dict.maxWordId()), m_lsrWordStates, m_activeLibRelPath);
    m_wordsLearned = static_cast<int>(m_lsrWordStates.size());
    if (m_hasLoadedPet && !m_opts.smokeTest) {
        SaveManager::saveNsrFile(saveDir(), m_nsrState);
    }

    m_libScroll = 0;
    m_libFocusIdx = 0;
    m_libSearchText.clear();
    closeLibraryWordCard();
    m_miniGames.onTextbookChanged();
    return true;
}

void App::openSelectLibModal() {
    m_libCandidates.clear();
    m_selectLibIdx = 0;
    m_selectLibScroll = 0;
    m_selectLibScrollDragging = false;
    std::error_code ec;
    std::filesystem::path root = fsFromUtf8(m_opts.rootDir + "/assets/usrdisk");
    auto scanDir = [&](const std::filesystem::path& dir, const std::string& prefix) {
        for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
            if (entry.is_regular_file()) {
                auto u8name = entry.path().filename().u8string();
                std::string fname(u8name.begin(), u8name.end());
                if (fname.size() >= 4 && fname.substr(fname.size() - 4) == ".bin") {
                    std::string rel = prefix.empty() ? fname : (prefix + "/" + fname);
                    std::string rootName;
                    if (CwjlDict::probeDictInfo(resolveDictPath(rel), rootName)) {
                        m_libCandidates.push_back(LibCandidate{rel, rootName});
                    }
                }
            }
        }
    };
    if (std::filesystem::exists(root, ec)) {
        scanDir(root, "");
        for (const auto& entry : std::filesystem::directory_iterator(root, ec)) {
            if (entry.is_directory()) {
                auto u8sub = entry.path().filename().u8string();
                std::string sub(u8sub.begin(), u8sub.end());
                scanDir(entry.path(), sub);
            }
        }
    }
    for (int i = 0; i < static_cast<int>(m_libCandidates.size()); ++i) {
        if (m_libCandidates[static_cast<size_t>(i)].relPath == m_activeLibRelPath) {
            m_selectLibIdx = i;
            break;
        }
    }
    m_selectLibOpen = true;
}

void App::openLibrary() {
    m_libSearchText.clear();
    m_libScroll = 0;
    m_libFocusIdx = 0;
    m_libPressedBtn = -1;
    m_libScrollDragging = false;
    m_libSoftKeyOpen = false;
    closeLibraryWordCard();
    m_hudOverlay = HudOverlay::LibraryPreview;
    SDL_StartTextInput();
    if (!m_dict.isLoaded()) {
        openSelectLibModal();
    }
}

void App::applyLibrarySearch() {
    if (!m_dict.isLoaded() || m_dict.azIndexTable().empty()) {
        m_libScroll = 0;
        m_libFocusIdx = 0;
        return;
    }
    if (m_libSearchText.empty()) {
        m_libScroll = 0;
        m_libFocusIdx = 0;
        return;
    }
    int total = static_cast<int>(m_dict.azIndexTable().size());
    int idx = m_dict.findFirstAZIndexOfWord(m_libSearchText);
    m_libFocusIdx = std::clamp(idx, 0, std::max(0, total - 1));
    m_libScroll = std::clamp(m_libFocusIdx, 0, std::max(0, total - 8));
}

void App::openLibraryWordCard(uint32_t wordId) {
    CwjlWord w;
    if (!m_dict.readWord(wordId, w)) return;
    m_libCardWord = std::move(w);
    m_libCardTab = 0;
    m_libCardOpen = true;
    m_libCardPicTex = nullptr;
    m_libCardPicW = 0;
    m_libCardPicH = 0;
    if (m_libCardWord.hasPic) {
        auto picBytes = m_dict.readWordPicBytes(m_libCardWord.id);
        if (!picBytes.empty()) {
            m_libCardPicTex = loadTextureFromMemory(
                "libwordpic:" + m_activeLibRelPath + ":" + std::to_string(m_libCardWord.id),
                picBytes, &m_libCardPicW, &m_libCardPicH);
        }
    }
    if (m_sysDict.canSound(m_libCardWord.word)) {
        playWordSound(m_libCardWord.word);
    }
}

void App::closeLibraryWordCard() {
    if (m_libCardOpen) {
        stopWordSound();
    }
    m_libCardOpen = false;
    m_libCardPicTex = nullptr;
    m_libCardPicW = 0;
    m_libCardPicH = 0;
}

void App::openHelpPopup(const std::string& tagUtf8) {
    m_helpPopup.open(assetPePath("help.txt"), tagUtf8, &m_text);
}

void App::openSystemSet() {
    if (m_scene == SceneKind::MapView && m_hasLoadedPet && !m_opts.smokeTest) {
        savePetAndStudyState();
    }
    m_sysSetOpen = true;
    m_sysSetNoDemoMsgOpen = false;
    m_sysSetNoDemoClosePressed = false;
}

void App::applyAudioVolume(bool persistEnv) {
    if (m_audioReady) {
        int effVol = m_muted ? 0 : m_volume;
        Mix_VolumeMusic(effVol);
        Mix_Volume(-1, effVol);
        if (m_muted) {
            Mix_PauseMusic();
            Mix_HaltChannel(-1);
        } else {
            if (Mix_PausedMusic()) Mix_ResumeMusic();
            else if (m_currentMusic) Mix_PlayMusic(m_currentMusic, -1);
        }
    }
    m_videoPlayer.setVolume(m_volume, m_muted);
    updateWindowTitle();
    if (persistEnv && !m_opts.smokeTest) {
        SaveManager::saveSysEnv(saveDir(), !m_muted, m_volume);
    }
}

bool App::openMiniGameVenue(int functionId) {
    MiniGameHost host;
    host.renderer = m_renderer;
    host.text = &m_text;
    host.dict = &m_dict;
    host.sysDict = &m_sysDict;
    host.nsrPack = &m_nsrPack;
    host.lsrWordStates = &m_lsrWordStates;
    host.loadFileTex = [this](const std::string& rel, int* w, int* h) {
        return loadTextureFile(rel, w, h);
    };
    host.loadMemTex = [this](const std::string& key, const std::vector<uint8_t>& bytes, int* w, int* h) {
        return loadTextureFromMemory(key, bytes, w, h);
    };
    host.loadFileBytes = [this](const std::string& rel) {
        return readWholeFileUtf8(assetPePath(rel));
    };
    host.onReward = [this](int goldDelta, int expDelta, int potentialDelta,
                           int contestWordsDelta, int schoolWordsDelta, int wordsLearned) {
        m_playerGold += goldDelta;
        m_petExp += expDelta;
        m_petPotential += potentialDelta;
        m_contestWordNum += contestWordsDelta;
        m_schoolWordNum += schoolWordsDelta;
        m_honorCups = std::min(10, m_contestWordNum / 500);
        m_honorMedals = std::min(27, m_schoolWordNum / 200);
        m_wordsLearned += wordsLearned;
        m_petEnergy = std::max(5, m_petEnergy - 5);
        m_petCleanness = std::max(5, m_petCleanness - 4);
        if (expDelta > 0 || potentialDelta > 0) {
            checkAndApplyPetUpgrade();
        }
        if (m_hasLoadedPet && !m_opts.smokeTest) {
            savePetAndStudyState();
        }
    };
    host.onPlayMusic = [this](const std::string& bgm) { playBgm(bgm); };
    host.onPlaySfx = [this](const std::string& sfx) { playSfx(sfx); };
    host.onPlayWordSound = [this](const std::string& w) { playWordSound(w); };
    host.onStopWordSound = [this]() { stopWordSound(); };
    host.onPlayGameSound = [this](const std::string& rel) { playGameSound(rel); };
    host.onStopGameSound = [this]() { stopGameSound(); };
    host.isGameSoundIdle = [this]() { return isGameSoundIdle(); };
    host.onExit = [this]() { closeActiveOverlay(); };
    host.onOpenSelectLib = [this]() { openSelectLibModal(); };
    host.helpTxtPath = assetPePath("help.txt");
    host.petSpecies = m_petSpecies;
    host.petLevel = m_petLevel;
    host.petNameUtf8 = m_petNameUtf8;
    m_honorCups = std::min(10, m_contestWordNum / 500);
    m_honorMedals = std::min(27, m_schoolWordNum / 200);
    host.honorCups = m_honorCups;
    host.honorMedals = m_honorMedals;
    host.totalWordsLearned = m_wordsLearned;

    if (!m_miniGames.openVenue(functionId, std::move(host))) {
        return false;
    }
    if (functionId == 7 && m_audioReady && Mix_PlayingMusic()) {
        Mix_PauseMusic();
    }
    m_hudOverlay = HudOverlay::MiniGame;
    return true;
}

void App::executePendingMapAction() {
    PendingMapAction act = m_pendingAction;
    m_pendingAction = PendingMapAction{};

    if (act.kind == PendingMapAction::Kind::Portal && act.targetMapId > 0) {
        enterMap(act.targetMapId, act.destX, act.destY);
    } else if (act.kind == PendingMapAction::Kind::NpcTalk) {
        // 1:1 with QScreenWindows::JudgeOrientation (QScreenWindows.c:188-235, 2218-2220):
        // face the NPC before opening the dialog
        for (const auto& npc : m_mapNpcs) {
            if (npc.itemType == 5 && npc.npcId == act.npcId) {
                double npcCenterX = npc.posX * m_map.gridWidth + npc.frameW * 0.5;
                double npcCenterY = npc.posY * m_map.gridHeight + npc.frameH * 0.5;
                double petCenterX = m_petPxX + m_map.gridWidth * 0.5;
                double petCenterY = m_petPxY + m_map.gridHeight * 0.5;
                int dir = judgeMapOrientation(npcCenterX - petCenterX, npcCenterY - petCenterY);
                if (dir >= 0) m_petDir = dir;
                m_petFrame = 0;
                break;
            }
        }
        auto nit = m_npcs.find(act.npcId);
        if (nit != m_npcs.end()) {
            openNpcDialog(nit->second.nameUtf8, nit->second.wordsUtf8, nit->second.headPng);
        } else {
            openNpcDialog("NPC", "...", act.headPng);
        }
    } else if (act.kind == PendingMapAction::Kind::BuildingNotice) {
        if (act.functionId == 1) {
            enterHome(1, 55, 222);
        } else if (act.functionId == 2) {
            openShop();
        } else if (act.functionId == 10) {
            openHospital();
        } else if (act.functionId == 11) {
            openLibrary();
        } else if (act.functionId >= 3 && act.functionId <= 9) {
            if (!openMiniGameVenue(act.functionId)) {
                openNpcDialog("提示", "该场所词库资源未就绪，请检查 dict.bin。", 0);
            }
        } else {
            openNpcDialog("提示", "该场所功能正在建设中，敬请期待。", 0);
        }
    } else if (act.kind == PendingMapAction::Kind::MonsterBattle) {
        triggerMonsterEncounter(act.monsterIdx);
    }
}

bool App::enterHome(int roomIdx, int petCenterX, int petFootY) {
    m_homeRoomIdx = std::clamp(roomIdx, 0, 2);
    m_homePetX = static_cast<double>(std::clamp(petCenterX, 18, 302));
    m_homePetY = static_cast<double>(std::clamp(petFootY, kHomeFloorTopY, kHomeFloorBotY));
    m_homeTargetX = m_homePetX;
    m_homeTargetY = m_homePetY;
    m_homeWalking = false;
    m_homeWalkAccum = 0.0;
    m_homeWalkWaypoints.clear();
    m_homePendingAction = PendingHomeAction{};
    m_homeActivity = HomeActivity::None;
    m_homeActivityItemIdx = -1;
    m_homeActivityTimer = 0.0;
    m_homeDecorateMode = false;
    m_homeDecorSelectedIdx = -1;
    m_homeOperateMenuOpen = false;
    m_homeMoveArrowsVisible = false;
    m_homeTipOpen = false;
    m_homeReplaceItemIdx = -1;
    m_petDir = 0;
    m_petFrame = 0;
    m_menuOpen = false;
    m_hudOverlay = HudOverlay::None;
    m_homeEnterElapsedSec = 0.0;
    m_homeDialogTimer = 0.0;
    m_homeDialogInterval = 30.0;
    m_scene = SceneKind::HomeRoom;
    playBgm(kHomeBgm);
    updateWindowTitle();
    return true;
}

int App::judgeMapOrientation(double dx, double dy) {
    double ax = std::abs(dx);
    double ay = std::abs(dy);
    if (ax > ay) return (dx < 0.0) ? 2 : 3;
    if (ay > ax) return (dy < 0.0) ? 1 : 0;
    return -1;
}

// 1:1 with T_room::road_data_generate (T_room.c:3626-3786):
// 3-segment orthogonal 6px/step path routed through corridor Y = 195 (0xc3)
std::vector<std::pair<int, int>> App::generateHomeRoad(int sx, int sy, int gx, int gy) {
    constexpr int kHomeCorridorY = 195;
    constexpr int kHomeStepPx = 6;
    gx = std::clamp(gx, 18, 302);
    gy = std::clamp(gy, kHomeFloorTopY, kHomeFloorBotY);

    std::vector<std::pair<int, int>> pts;
    int cx = sx;
    int cy = sy;
    if (cy < kHomeCorridorY) {
        while (cy < kHomeCorridorY) {
            cy = std::min(kHomeCorridorY, cy + kHomeStepPx);
            pts.emplace_back(cx, cy);
        }
    }
    while (cx != gx) {
        cx = (cx < gx) ? std::min(gx, cx + kHomeStepPx) : std::max(gx, cx - kHomeStepPx);
        pts.emplace_back(cx, cy);
    }
    while (cy != gy) {
        cy = (cy < gy) ? std::min(gy, cy + kHomeStepPx) : std::max(gy, cy - kHomeStepPx);
        pts.emplace_back(cx, cy);
    }
    return pts;
}

int App::homeItemLayer(int position) {
    if (position == 4 || position == 5) return 1;
    if (position == 3) return 4;
    if (position == 2 || position == 6 || position == 7) return 3;
    return 2; // position == 0, 1, 8
}

int App::getHomeGridStep() const {
    for (const auto& hi : m_homeItems) {
        if (hi.room != m_homeRoomIdx) continue;
        if (hi.position == 4 || (hi.id & 0xff0000) == 0) {
            int w = 40, h = 40;
            const_cast<App*>(this)->getRessPicTexture("decorate.bin", static_cast<uint32_t>(hi.pictureId), &w, &h);
            if (w > 0) return w;
        }
    }
    return 40;
}

SDL_Rect App::getHomeItemRect(const HomeItemDef& hi) const {
    int w = 40, h = 40;
    const_cast<App*>(this)->getRessPicTexture("decorate.bin", static_cast<uint32_t>(hi.pictureId), &w, &h);
    return SDL_Rect{hi.roomX, hi.roomY, w, h};
}

bool App::homeDetectIntersects(int roomIdx, int layer, const SDL_Rect& testRect,
                               int ignoreIdx, int* outHitIdx) const {
    if (outHitIdx) *outHitIdx = -1;
    auto rectsIntersect = [](const SDL_Rect& a, const SDL_Rect& b) {
        return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
    };
    for (size_t i = 0; i < m_homeItems.size(); ++i) {
        if (static_cast<int>(i) == ignoreIdx) continue;
        const auto& hi = m_homeItems[i];
        if (hi.room != roomIdx) continue;
        if (homeItemLayer(hi.position) != layer) continue;
        SDL_Rect r = getHomeItemRect(hi);
        if (rectsIntersect(testRect, r)) {
            if (outHitIdx) *outHitIdx = static_cast<int>(i);
            return true;
        }
    }
    if (layer == 3) {
        for (size_t i = 0; i < m_homeItems.size(); ++i) {
            if (static_cast<int>(i) == ignoreIdx) continue;
            const auto& hi = m_homeItems[i];
            if (hi.room != roomIdx) continue;
            if ((hi.id & 0xff0000) != 0x40000) continue;
            SDL_Rect r = getHomeItemRect(hi);
            if (rectsIntersect(testRect, r)) {
                if (outHitIdx) *outHitIdx = static_cast<int>(i);
                return true;
            }
        }
    }
    return false;
}

int App::pickHomeDecorationAt(int lx, int ly) const {
    for (int targetLayer : {4, 3, 2}) {
        for (int i = static_cast<int>(m_homeItems.size()) - 1; i >= 0; --i) {
            const auto& hi = m_homeItems[static_cast<size_t>(i)];
            if (hi.room != m_homeRoomIdx) continue;
            if (homeItemLayer(hi.position) != targetLayer) continue;
            SDL_Rect r = getHomeItemRect(hi);
            if (hitRect(lx, ly, r.x, r.y, r.w, r.h)) {
                return i;
            }
        }
    }
    return -1;
}

bool App::homeCanMoveInDir(int homeIdx, int dir, int* outSwapIdx) const {
    if (outSwapIdx) *outSwapIdx = -1;
    if (homeIdx < 0 || homeIdx >= static_cast<int>(m_homeItems.size())) return false;
    const auto& cur = m_homeItems[static_cast<size_t>(homeIdx)];
    if (cur.moved == 0) return false;
    int step = getHomeGridStep();
    SDL_Rect curRect = getHomeItemRect(cur);
    int layer = homeItemLayer(cur.position);

    if (dir > 0) {
        if (curRect.x >= kLogicalW - step) return false;
        SDL_Rect testRect{curRect.x + step, curRect.y, curRect.w, curRect.h};
        int hitIdx = -1;
        if (!homeDetectIntersects(m_homeRoomIdx, layer, testRect, homeIdx, &hitIdx)) {
            return (curRect.x + step + curRect.w <= kLogicalW);
        }
        if (hitIdx < 0 || m_homeItems[static_cast<size_t>(hitIdx)].moved == 0 ||
            homeItemLayer(m_homeItems[static_cast<size_t>(hitIdx)].position) != layer) {
            return false;
        }
        SDL_Rect hitRectR = getHomeItemRect(m_homeItems[static_cast<size_t>(hitIdx)]);
        if (curRect.x + hitRectR.w + curRect.w > kLogicalW) return false;
        SDL_Rect swapRect1{curRect.x, hitRectR.y, hitRectR.w, hitRectR.h};
        int dmy = -1;
        if (homeDetectIntersects(m_homeRoomIdx, layer, swapRect1, homeIdx, &dmy) && dmy != hitIdx) return false;
        // Check ignoring both homeIdx and hitIdx properly:
        auto hitsOther = [&](const SDL_Rect& rc) {
            for (size_t i = 0; i < m_homeItems.size(); ++i) {
                if (static_cast<int>(i) == homeIdx || static_cast<int>(i) == hitIdx) continue;
                const auto& o = m_homeItems[i];
                if (o.room != m_homeRoomIdx) continue;
                int ol = homeItemLayer(o.position);
                if (ol != layer && !(layer == 3 && (o.id & 0xff0000) == 0x40000)) continue;
                SDL_Rect r = getHomeItemRect(o);
                if (rc.x < r.x + r.w && r.x < rc.x + rc.w && rc.y < r.y + r.h && r.y < rc.y + rc.h) {
                    return true;
                }
            }
            return false;
        };
        SDL_Rect swapRect2{curRect.x + hitRectR.w, curRect.y, curRect.w, curRect.h};
        if (hitsOther(swapRect1) || hitsOther(swapRect2)) return false;
        if (outSwapIdx) *outSwapIdx = hitIdx;
        return true;
    } else {
        if (curRect.x < step) return false;
        SDL_Rect testRect{curRect.x - step, curRect.y, curRect.w, curRect.h};
        int hitIdx = -1;
        if (!homeDetectIntersects(m_homeRoomIdx, layer, testRect, homeIdx, &hitIdx)) {
            return (curRect.x - step >= 0);
        }
        if (hitIdx < 0 || m_homeItems[static_cast<size_t>(hitIdx)].moved == 0 ||
            homeItemLayer(m_homeItems[static_cast<size_t>(hitIdx)].position) != layer) {
            return false;
        }
        SDL_Rect hitRectL = getHomeItemRect(m_homeItems[static_cast<size_t>(hitIdx)]);
        auto hitsOther = [&](const SDL_Rect& rc) {
            for (size_t i = 0; i < m_homeItems.size(); ++i) {
                if (static_cast<int>(i) == homeIdx || static_cast<int>(i) == hitIdx) continue;
                const auto& o = m_homeItems[i];
                if (o.room != m_homeRoomIdx) continue;
                int ol = homeItemLayer(o.position);
                if (ol != layer && !(layer == 3 && (o.id & 0xff0000) == 0x40000)) continue;
                SDL_Rect r = getHomeItemRect(o);
                if (rc.x < r.x + r.w && r.x < rc.x + rc.w && rc.y < r.y + r.h && r.y < rc.y + rc.h) {
                    return true;
                }
            }
            return false;
        };
        SDL_Rect swapRect1{hitRectL.x, curRect.y, curRect.w, curRect.h};
        SDL_Rect swapRect2{hitRectL.x + curRect.w, hitRectL.y, hitRectL.w, hitRectL.h};
        if (hitsOther(swapRect1) || hitsOther(swapRect2)) return false;
        if (outSwapIdx) *outSwapIdx = hitIdx;
        return true;
    }
}

void App::updateHomeDecorArrows() {
    m_homeMoveArrowsVisible = false;
    m_homeCanMoveLeft = false;
    m_homeCanMoveRight = false;
    m_homeMoveLeftSwapIdx = -1;
    m_homeMoveRightSwapIdx = -1;
    if (m_homeDecorSelectedIdx < 0 ||
        m_homeDecorSelectedIdx >= static_cast<int>(m_homeItems.size())) {
        return;
    }
    const auto& cur = m_homeItems[static_cast<size_t>(m_homeDecorSelectedIdx)];
    if (cur.moved == 0) return;
    SDL_Rect r = getHomeItemRect(cur);
    m_homeCanMoveLeft = homeCanMoveInDir(m_homeDecorSelectedIdx, -1, &m_homeMoveLeftSwapIdx);
    m_homeCanMoveRight = homeCanMoveInDir(m_homeDecorSelectedIdx, +1, &m_homeMoveRightSwapIdx);
    m_homeLeftArrowRect = SDL_Rect{std::max(0, r.x - 18), r.y + 10, 16, 22};
    m_homeRightArrowRect = SDL_Rect{std::min(kLogicalW - 16, r.x + r.w), r.y + 10, 16, 22};
    m_homeMoveArrowsVisible = (m_homeCanMoveLeft || m_homeCanMoveRight);
}

void App::homeMoveSelected(int dir) {
    if (m_homeDecorSelectedIdx < 0 ||
        m_homeDecorSelectedIdx >= static_cast<int>(m_homeItems.size())) {
        return;
    }
    int swapIdx = -1;
    if (!homeCanMoveInDir(m_homeDecorSelectedIdx, dir, &swapIdx)) return;
    int step = getHomeGridStep();
    auto& cur = m_homeItems[static_cast<size_t>(m_homeDecorSelectedIdx)];
    SDL_Rect curRect = getHomeItemRect(cur);
    if (swapIdx < 0) {
        cur.roomX += dir * step;
    } else {
        auto& other = m_homeItems[static_cast<size_t>(swapIdx)];
        SDL_Rect otherRect = getHomeItemRect(other);
        if (dir > 0) {
            other.roomX = curRect.x;
            cur.roomX = curRect.x + otherRect.w;
        } else {
            cur.roomX = otherRect.x;
            other.roomX = otherRect.x + curRect.w;
        }
    }
    updateHomeDecorArrows();
    if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
}

bool App::homeAddDecoration(int itemId) {
    auto it = m_items.find(itemId);
    if (it == m_items.end()) return false;
    const ItemDef& item = it->second;
    const int hiType = itemId & 0xFF0000;

    auto makeHomeItem = [&](int rx, int ry) {
        HomeItemDef h;
        h.id = item.id;
        h.nameUtf8 = item.nameUtf8;
        h.room = m_homeRoomIdx;
        h.roomX = rx;
        h.roomY = ry;
        h.position = item.position;
        h.moved = item.moved;
        h.functionId = item.functionId;
        h.cleanness = item.cleanness;
        h.bloodPerSec = item.bloodPerSec;
        h.pictureId = item.pictureId;
        h.iconId = item.iconId;
        return h;
    };

    if (hiType == 0 || hiType == 0x10000) {
        int oldId = 0;
        for (auto& existing : m_homeItems) {
            if (existing.room == m_homeRoomIdx && (existing.id & 0xFF0000) == hiType) {
                oldId = existing.id;
                existing = makeHomeItem(existing.roomX, existing.roomY);
                break;
            }
        }
        if (oldId == 0) {
            m_homeItems.push_back(makeHomeItem(179, 39));
        } else {
            addInventoryItem(oldId, 1);
        }
        removeInventoryItem(itemId, 1);
        if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
        showHomeTip({"物品已经摆到房间内!"});
        return true;
    }

    if (item.moved == 0) {
        showHomeTip({"该物品只能在替换模式下使用！"});
        return false;
    }

    int fw = 40, fh = 40;
    if (!getRessPicTexture("decorate.bin", static_cast<uint32_t>(item.pictureId), &fw, &fh)) {
        return false;
    }
    int step = getHomeGridStep();
    int putY = 0;
    if (item.position == 0) {
        putY = 0;
    } else if (item.position == 1) {
        putY = step;
    } else if (item.position == 2) {
        putY = (160 - fh) + 20;
    } else if (item.position == 3) {
        putY = 240 - fh;
    } else {
        showHomeTip({"真是对不起，此物品", "无法添加 !"});
        return false;
    }

    int layer = homeItemLayer(item.position);
    for (int x = 0; x + fw <= kLogicalW; x += step) {
        SDL_Rect cand{x, putY, fw, fh};
        if (!homeDetectIntersects(m_homeRoomIdx, layer, cand, -1, nullptr)) {
            m_homeItems.push_back(makeHomeItem(x, putY));
            removeInventoryItem(itemId, 1);
            if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
            showHomeTip({"物品已经摆到房间内!"});
            return true;
        }
    }

    showHomeTip({"东西很漂亮，", "可惜摆不下 !"});
    return false;
}

bool App::homeReplaceDecoration(int homeIdx, int newItemId) {
    if (homeIdx < 0 || homeIdx >= static_cast<int>(m_homeItems.size())) return false;
    auto it = m_items.find(newItemId);
    if (it == m_items.end()) return false;
    const ItemDef& newItem = it->second;
    HomeItemDef& target = m_homeItems[static_cast<size_t>(homeIdx)];
    if (newItem.position != target.position) {
        showHomeTip({"类型不同，无法替换!"});
        return false;
    }
    int oldId = target.id;
    target.id = newItem.id;
    target.nameUtf8 = newItem.nameUtf8;
    target.position = newItem.position;
    target.moved = newItem.moved;
    target.functionId = newItem.functionId;
    target.cleanness = newItem.cleanness;
    target.bloodPerSec = newItem.bloodPerSec;
    target.pictureId = newItem.pictureId;
    target.iconId = newItem.iconId;
    removeInventoryItem(newItemId, 1);
    addInventoryItem(oldId, 1);
    if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
    showHomeTip({"物品已经摆到房间内!"});
    return true;
}

bool App::homeDeleteDecoration(int homeIdx) {
    if (homeIdx < 0 || homeIdx >= static_cast<int>(m_homeItems.size())) return false;
    int oldId = m_homeItems[static_cast<size_t>(homeIdx)].id;
    m_homeItems.erase(m_homeItems.begin() + static_cast<std::ptrdiff_t>(homeIdx));
    m_homeDecorSelectedIdx = -1;
    m_homeOperateMenuOpen = false;
    m_homeMoveArrowsVisible = false;
    addInventoryItem(oldId, 1);
    if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
    return true;
}

void App::showHomeTip(const std::vector<std::string>& lines) {
    m_homeTipLines = lines;
    m_homeTipOpen = true;
}

std::vector<std::string> App::wrapDialogText(const std::string& utf8, int maxWidthPx, int fontSize, bool bold) {
    std::vector<std::string> out;
    if (utf8.empty()) return out;
    auto nextCharLen = [](const std::string& s, size_t idx) -> size_t {
        unsigned char c = static_cast<unsigned char>(s[idx]);
        if ((c & 0x80) == 0) return 1;
        if ((c & 0xE0) == 0xC0) return std::min<size_t>(2, s.size() - idx);
        if ((c & 0xF0) == 0xE0) return std::min<size_t>(3, s.size() - idx);
        if ((c & 0xF8) == 0xF0) return std::min<size_t>(4, s.size() - idx);
        return 1;
    };
    std::string cur;
    size_t i = 0;
    while (i < utf8.size()) {
        if (utf8[i] == '\r') { ++i; continue; }
        if (utf8[i] == '\n') {
            out.push_back(cur);
            cur.clear();
            ++i;
            continue;
        }
        size_t clen = nextCharLen(utf8, i);
        std::string ch = utf8.substr(i, clen);
        std::string cand = cur + ch;
        int w = 0, h = 0;
        m_text.measureText(cand, fontSize, bold, 0, w, h);
        if (!cur.empty() && w > maxWidthPx) {
            out.push_back(cur);
            cur = ch;
        } else {
            cur = std::move(cand);
        }
        i += clen;
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

void App::startHomeWalkTo(int targetX, int targetY, PendingHomeAction action) {
    int clampedX = std::clamp(targetX, 18, 302);
    int clampedY = std::clamp(targetY, kHomeFloorTopY, kHomeFloorBotY);
    m_homeTargetX = static_cast<double>(clampedX);
    m_homeTargetY = static_cast<double>(clampedY);
    m_homePendingAction = action;
    m_homeWalkAccum = 0.0;
    auto road = generateHomeRoad(static_cast<int>(std::lround(m_homePetX)),
                                 static_cast<int>(std::lround(m_homePetY)),
                                 clampedX, clampedY);
    m_homeWalkWaypoints.assign(road.begin(), road.end());
    if (m_homeWalkWaypoints.empty()) {
        m_homeWalking = false;
        m_petFrame = 0;
        executePendingHomeAction();
    } else {
        m_homeWalking = true;
    }
}

void App::executePendingHomeAction() {
    PendingHomeAction act = m_homePendingAction;
    m_homePendingAction = PendingHomeAction{};
    if (act.kind == PendingHomeAction::Kind::SwitchRoom) {
        enterHome(act.targetRoom, act.targetX, act.targetY);
    } else if (act.kind == PendingHomeAction::Kind::GoOutToWorld) {
        // Matches T_room::dialog_event_goout -> Map 2 (24, 19)
        enterMap(2, 24, 19);
    } else if (act.kind == PendingHomeAction::Kind::EnterSleep) {
        m_homeActivity = HomeActivity::Sleeping;
        m_homeActivityItemIdx = act.itemIdx;
        m_homeActivityTimer = 0.0;
        m_petDir = 0;
        m_petFrame = 0;
    } else if (act.kind == PendingHomeAction::Kind::EnterBath) {
        m_homeActivity = HomeActivity::Bathing;
        m_homeActivityItemIdx = act.itemIdx;
        m_homeActivityTimer = 0.0;
        m_petDir = 0;
        m_petFrame = 0;
    }
}

bool App::enterMap(int mapId, int spawnOverrideX, int spawnOverrideY) {
    std::string iniRel = "ini/" + std::to_string(mapId) + ".ini";
    MapData nextMap;
    if (!nextMap.load(assetPePath(iniRel))) {
        std::cerr << "[Map] Failed to parse " << iniRel << "\n";
        return false;
    }

    std::string bgRel = "icons/" + std::to_string(nextMap.backgroundId) + ".png";
    SDL_Texture* bgTex = loadTextureFile(bgRel);
    if (!bgTex) {
        std::cerr << "[Map] Failed to load map background " << bgRel << "\n";
        return false;
    }

    m_map = std::move(nextMap);
    m_currentMapId = mapId;
    m_mapBgTex = bgTex;
    m_menuOpen = false;
    m_hudOverlay = HudOverlay::None;
    m_homeDecorateMode = false;
    m_homeDecorSelectedIdx = -1;
    m_homeOperateMenuOpen = false;
    m_homeMoveArrowsVisible = false;
    m_homeTipOpen = false;
    m_homeReplaceItemIdx = -1;

    // Build runtime walkability grid from lineSet + blocking decorations
    m_runtimeWalkable.assign(static_cast<size_t>(m_map.width * m_map.height), 0);
    for (int ty = 0; ty < m_map.height; ++ty) {
        for (int tx = 0; tx < m_map.width; ++tx) {
            if (m_map.isWalkable(tx, ty)) {
                m_runtimeWalkable[static_cast<size_t>(ty * m_map.width + tx)] = 1;
            }
        }
    }

    auto loadFrames = [this](const std::vector<int>& ids, std::vector<SDL_Texture*>& outFrames, int& outW, int& outH) {
        for (int fid : ids) {
            int fw = 0, fh = 0;
            if (SDL_Texture* t = loadTextureFile("icons/" + std::to_string(fid) + ".png", &fw, &fh)) {
                outFrames.push_back(t);
                if (outW == 0) {
                    outW = fw;
                    outH = fh;
                }
            }
        }
    };

    // Load animated NPCs (ItemType 5 & visible ItemType 7)
    m_mapNpcs.clear();
    for (const auto& item : m_map.items) {
        if (item.visible != 1) continue;
        if (item.itemType == 5 || item.itemType == 7) {
            auto nit = m_npcs.find(item.itemId);
            if (nit == m_npcs.end()) continue;
            MapNpcInstance inst;
            inst.itemType = item.itemType;
            inst.enable = item.enable;
            inst.npcId = nit->second.id;
            inst.posX = item.posX;
            inst.posY = item.posY;
            inst.walkToX = item.walkToX;
            inst.walkToY = item.walkToY;
            inst.headPng = nit->second.headPng;
            inst.nameUtf8 = nit->second.nameUtf8;
            inst.wordsUtf8 = nit->second.wordsUtf8;
            loadFrames(nit->second.cartonIds, inst.frames, inst.frameW, inst.frameH);
            if (!inst.frames.empty()) {
                // MapWALKGIVEPOINTS (ItemType 5, visible == 1) blocks sprite tiles;
                // MapDECORATION (ItemType 7) renders animated Carton frames without blocking walking
                if (item.itemType == 5) {
                    int tw = std::max(1, (inst.frameW + m_map.gridWidth / 2) / m_map.gridWidth);
                    int th = std::max(1, (inst.frameH + m_map.gridHeight / 2) / m_map.gridHeight);
                    for (int dy = 0; dy < th; ++dy) {
                        for (int dx = 0; dx < tw; ++dx) {
                            int bx = item.posX + dx;
                            int by = item.posY + dy;
                            if (bx >= 0 && by >= 0 && bx < m_map.width && by < m_map.height) {
                                m_runtimeWalkable[static_cast<size_t>(by * m_map.width + bx)] = 0;
                            }
                        }
                    }
                }
                m_mapNpcs.push_back(std::move(inst));
            }
        }
    }
    // Keep clickable NPC walkTo stand tiles walkable if allowed by base map lineSet
    for (const auto& npc : m_mapNpcs) {
        if (npc.itemType == 5 && npc.enable == 1 && m_map.isWalkable(npc.walkToX, npc.walkToY)) {
            m_runtimeWalkable[static_cast<size_t>(npc.walkToY * m_map.width + npc.walkToX)] = 1;
        }
    }

    // Resolve spawn tile
    int spawnX = 3, spawnY = 11;
    if (spawnOverrideX >= 0 && spawnOverrideY >= 0 && isWalkableTile(spawnOverrideX, spawnOverrideY)) {
        spawnX = spawnOverrideX;
        spawnY = spawnOverrideY;
    } else if (spawnOverrideX >= 0 && spawnOverrideY >= 0 && findNearestWalkable(spawnOverrideX, spawnOverrideY, spawnX, spawnY)) {
    } else if (!m_map.items.empty() && isWalkableTile(m_map.items[0].walkToX, m_map.items[0].walkToY)) {
        spawnX = m_map.items[0].walkToX;
        spawnY = m_map.items[0].walkToY;
    } else if (!isWalkableTile(spawnX, spawnY)) {
        bool found = false;
        for (int y = 0; y < m_map.height && !found; ++y) {
            for (int x = 0; x < m_map.width && !found; ++x) {
                if (isWalkableTile(x, y)) {
                    spawnX = x;
                    spawnY = y;
                    found = true;
                }
            }
        }
    }

    m_petTileX = spawnX;
    m_petTileY = spawnY;
    m_spawnTileX = spawnX;
    m_spawnTileY = spawnY;
    m_suppressPortalUntilMoved = true;
    stopWalking(true);
    m_petDir = 0;

    // 1. Fixed map monsters (ItemType == 1, e.g., Map 6 卡罗格; render Carton on map, Wait in battle)
    m_mapMonsters.clear();
    m_mapEvents.clear();
    for (const auto& item : m_map.items) {
        if (item.itemType == 4 || item.itemType == 6) {
            MapEventInstance ev;
            ev.mapItemId = item.mapItemId;
            ev.itemType = item.itemType;
            ev.itemId = item.itemId;
            ev.eventId = item.eventId;
            ev.enable = item.enable;
            ev.visible = item.visible;
            ev.posX = item.posX;
            ev.posY = item.posY;
            ev.walkToX = item.walkToX;
            ev.walkToY = item.walkToY;
            if (item.itemType == 6 && item.itemId > 0) {
                auto iit = m_items.find(item.itemId);
                if (iit != m_items.end() && iit->second.iconId > 0) {
                    ev.tex = loadTextureFile("icons/" + std::to_string(iit->second.iconId) + ".png", &ev.w, &ev.h);
                }
            }
            m_mapEvents.push_back(std::move(ev));
            continue;
        }
        if (item.itemType != 1) continue;
        auto mit = m_monsters.find(item.itemId);
        if (mit == m_monsters.end()) continue;

        MapMonsterInstance mon;
        mon.mapItemId = item.mapItemId;
        mon.monsterId = mit->second.id;
        mon.level = std::max(1, item.randomLevel);
        mon.selecAAR = item.selecAAR;
        mon.enable = item.enable;
        mon.visible = (item.visible == 1);
        mon.tileX = item.posX;
        mon.tileY = item.posY;
        mon.headPng = mit->second.headPng;
        mon.nameUtf8 = mit->second.nameUtf8;
        loadFrames(mit->second.cartonIds, mon.frames, mon.frameW, mon.frameH);
        loadFrames(mit->second.waitIds, mon.battleFrames, mon.battleW, mon.battleH);
        if (mon.visible && mon.frameW > 0 && mon.frameH > 0) {
            mon.cellW = std::max(1, (mon.frameW + m_map.gridWidth - 1) / m_map.gridWidth);
            mon.cellH = std::max(1, (mon.frameH + m_map.gridHeight - 1) / m_map.gridHeight);
        } else {
            mon.cellW = 1;
            mon.cellH = 1;
        }
        m_mapMonsters.push_back(std::move(mon));
    }

    // Apply saved petrundata.ini overrides (QScreenWindows::updateMapItemsData)
    applyMapRunData();

    // 2. Random wild monsters (1:1 with QScreenWindows::loadRandomMonster, QScreenWindows.c:1408-1561)
    if (!m_map.monsterIds.empty() && m_map.limitedH >= 0 && m_map.limitedL >= 0 &&
        m_map.limitedL <= m_map.limitedH) {
        auto isTileOccupiedForMonster = [&](int x, int y) -> bool {
            if (!isWalkableTile(x, y)) return true;
            if (x == spawnX && y == spawnY) return true;
            for (const auto& it : m_map.items) {
                if (it.enable != 0 && it.containsTile(x, y)) return true;
            }
            for (const auto& mon : m_mapMonsters) {
                if (mon.enable != 0 && x >= mon.tileX && x < mon.tileX + mon.cellW &&
                    y >= mon.tileY && y < mon.tileY + mon.cellH) {
                    return true;
                }
            }
            return false;
        };

        std::vector<std::pair<int, int>> freeTiles;
        for (int y = 0; y < m_map.height; ++y) {
            for (int x = 0; x < m_map.width; ++x) {
                if (!isTileOccupiedForMonster(x, y)) {
                    freeTiles.emplace_back(x, y);
                }
            }
        }

        auto pickRandomMonsterPos = [&](int& outX, int& outY) -> bool {
            if (freeTiles.empty()) return false;
            for (int attempt = 0; attempt < 256; ++attempt) {
                int rx = std::rand() % std::max(1, m_map.width);
                int ry = std::rand() % std::max(1, m_map.height);
                if (!isTileOccupiedForMonster(rx, ry)) {
                    outX = rx;
                    outY = ry;
                    return true;
                }
            }
            for (const auto& pt : freeTiles) {
                if (!isTileOccupiedForMonster(pt.first, pt.second)) {
                    outX = pt.first;
                    outY = pt.second;
                    return true;
                }
            }
            return false;
        };

        int nextRandMapItemId = static_cast<int>(m_map.items.size()) + 100;
        const int levelSpan = (m_map.limitedH - m_map.limitedL) + 1;

        for (int i = 0; i < m_map.randomForMap; ++i) {
            int mid = m_map.monsterIds[static_cast<size_t>(std::rand()) % m_map.monsterIds.size()];
            auto mit = m_monsters.find(mid);
            if (mit == m_monsters.end()) continue;
            int mx = 0, my = 0;
            if (!pickRandomMonsterPos(mx, my)) break;
            int lv = m_map.limitedL + (std::rand() % levelSpan);
            if (lv < m_petLevel) lv = m_petLevel;

            MapMonsterInstance mon;
            mon.mapItemId = nextRandMapItemId++;
            mon.monsterId = mit->second.id;
            mon.level = std::max(1, lv);
            mon.selecAAR = 7;
            mon.enable = 1;
            mon.visible = false;
            mon.tileX = mx;
            mon.tileY = my;
            mon.cellW = 1;
            mon.cellH = 1;
            mon.headPng = mit->second.headPng;
            mon.nameUtf8 = mit->second.nameUtf8;
            loadFrames(mit->second.waitIds, mon.battleFrames, mon.battleW, mon.battleH);
            m_mapMonsters.push_back(std::move(mon));
        }

        for (int i = 0; i < m_map.randomForLevel; ++i) {
            int mid = m_map.monsterIds[static_cast<size_t>(std::rand()) % m_map.monsterIds.size()];
            auto mit = m_monsters.find(mid);
            if (mit == m_monsters.end()) continue;
            int mx = 0, my = 0;
            if (!pickRandomMonsterPos(mx, my)) break;

            MapMonsterInstance mon;
            mon.mapItemId = nextRandMapItemId++;
            mon.monsterId = mit->second.id;
            mon.level = std::max(1, m_petLevel);
            mon.selecAAR = 7;
            mon.enable = 1;
            mon.visible = false;
            mon.tileX = mx;
            mon.tileY = my;
            mon.cellW = 1;
            mon.cellH = 1;
            mon.headPng = mit->second.headPng;
            mon.nameUtf8 = mit->second.nameUtf8;
            loadFrames(mit->second.waitIds, mon.battleFrames, mon.battleW, mon.battleH);
            m_mapMonsters.push_back(std::move(mon));
        }
    }

    m_scene = SceneKind::MapView;

    if (!m_map.musicFile.empty()) {
        playBgm(m_map.musicFile);
    }

    std::cout << "[Map] Entered Map " << m_currentMapId << " (" << m_map.mapNameUtf8
              << "), size=" << m_map.picWidth << "x" << m_map.picHeight
              << ", npcs=" << m_mapNpcs.size()
              << ", monsters=" << m_mapMonsters.size()
              << ", bgm=" << m_map.musicFile
              << ", spawn=(" << m_petTileX << "," << m_petTileY << ")\n";
    updateWindowTitle();
    return true;
}

void App::getCameraOrigin(int& outCamX, int& outCamY) const {
    int centerPxX = static_cast<int>(std::lround(m_petPxX)) + m_map.gridWidth / 2;
    int centerPxY = static_cast<int>(std::lround(m_petPxY)) + m_map.gridHeight / 2;
    outCamX = std::clamp(centerPxX - kLogicalW / 2, 0, std::max(0, m_map.picWidth - kLogicalW));
    outCamY = std::clamp(centerPxY - kLogicalH / 2, 0, std::max(0, m_map.picHeight - kLogicalH));
}

bool App::startVideo(const std::string& relPathFromUsrDisk, const std::string& title, SceneKind returnScene) {
    std::string fullPath = assetUsrDiskPath(relPathFromUsrDisk);
    if (!std::filesystem::exists(fsFromUtf8(fullPath))) {
        return false;
    }
    stopBgm();
    bool enableAudio = m_audioReady && !m_opts.smokeTest;
    if (!m_videoPlayer.open(m_renderer, fullPath, enableAudio, m_volume, m_muted)) {
        if (returnScene == SceneKind::StartMenu) {
            playBgm(kStartMenuBgm);
        }
        return false;
    }
    m_videoReturnScene = returnScene;
    m_videoTitle = title;
    m_scene = SceneKind::VideoPlayer;
    m_pressedBtn = -1;
    updateWindowTitle();
    return true;
}

void App::finishVideo() {
    m_videoPlayer.close();
    m_scene = m_videoReturnScene;
    if (m_scene == SceneKind::StartMenu) {
        playBgm(kStartMenuBgm);
    }
    updateWindowTitle();
}

void App::enterHelpScreen(const std::string& jpgRelPath) {
    SDL_Texture* tex = loadTextureFile(jpgRelPath);
    if (!tex) return;
    m_helpTex = tex;
    m_helpName = jpgRelPath;
    m_scene = SceneKind::HelpViewer;
    updateWindowTitle();
}

std::string App::saveDir() const {
    return m_opts.rootDir + "/save";
}

bool App::isHomeFirstIn() const {
    return m_taskDb.queryValue("task0_hint0").empty();
}

bool App::isMapFirstIn() const {
    if (m_currentMapId == 2) return m_taskDb.queryValue("task0_hint1").empty();
    if (m_currentMapId == 4) return m_taskDb.queryValue("task0_hint2").empty();
    return false;
}

bool App::startNwf(const std::string& nwfNameUtf8, SceneKind returnScene) {
    for (const std::string& candidate : {assetUsrDiskPath("nwf/" + nwfNameUtf8),
                                         assetPePath("icons/nwf/" + nwfNameUtf8)}) {
        if (std::filesystem::exists(fsFromUtf8(candidate)) &&
            m_nwfPlayer.open(m_renderer, candidate)) {
            m_nwfReturnScene = returnScene;
            m_scene = SceneKind::NwfViewer;
            updateWindowTitle();
            return true;
        }
    }
    return false;
}

void App::finishNwf() {
    m_nwfPlayer.close();
    m_scene = m_nwfReturnScene;
    updateWindowTitle();
}

void App::openCreateTip() {
    m_createTipLines.clear();
    for (const char* para : kCreateTipParagraphs) {
        auto wrapped = wrapUtf8Lines(m_text, para, 12, kCreateTipBoxW);
        m_createTipLines.insert(m_createTipLines.end(), wrapped.begin(), wrapped.end());
    }
    m_createTipScrollPx = 0.0;
    m_createTipAutoScroll = true;
    m_createTipPressedBtn = -1;
    m_createTipDraggingScroll = false;
    m_scene = SceneKind::CreateTip;
    playBgm(kComicBgm);
    updateWindowTitle();
}

void App::createNewPetAndSave(int speciesId) {
    PetSaveData d = SaveManager::initNewPet(speciesId, m_opts.rootDir + "/assets/pe");
    m_petSpecies = d.petId;
    m_petNameUtf8 = d.nicknameUtf8;
    m_petVocation = d.vocation;
    m_petLevel = d.level;
    m_petMaxLevel = d.maxLevel;
    m_petStrength = d.strength;
    m_petWisdom = d.wisdom;
    m_petAgility = d.agility;
    m_petExp = d.exp;
    m_playerGold = d.money;
    m_petEnergy = d.energy;
    m_petMaxEnergy = d.maxEnergy;
    m_petHunger = d.hunger;
    m_petMaxHunger = d.maxHunger;
    m_petCleanness = d.cleanness;
    m_petMaxCleanness = d.maxCleanness;
    m_petHealth = d.health;
    m_petMaxHealth = d.maxHealth;
    m_petDear = d.friendly;
    m_petMaxDear = d.maxFriendly;
    m_petMood = d.mood;
    m_petMaxMood = d.maxMood;
    m_petPotential = d.potential;
    m_petPotentialUsed = d.potentialUsed;
    m_petBirth = d.birth;
    m_petLastSave = d.lastSave;

    loadPetSprites(m_petSpecies);

    if (m_petLastSave[0] >= 2000) {
        std::tm lt{};
        lt.tm_year = m_petLastSave[0] - 1900;
        lt.tm_mon = std::clamp(m_petLastSave[1] - 1, 0, 11);
        lt.tm_mday = std::clamp(m_petLastSave[2], 1, 31);
        lt.tm_hour = std::clamp(m_petLastSave[3], 0, 23);
        lt.tm_min = std::clamp(m_petLastSave[4], 0, 59);
        lt.tm_sec = std::clamp(m_petLastSave[5], 0, 59);
        lt.tm_isdst = -1;
        std::time_t savedT = std::mktime(&lt);
        std::time_t nowT = std::time(nullptr);
        if (savedT > 0 && nowT > savedT) {
            applyOfflineDecay(static_cast<int64_t>(nowT - savedT));
        }
    }
    m_statDecayTimer = 0.0;

    m_equippedArms.fill(0);
    m_homeItems = m_defaultHomeItems;
    m_homeDecorateMode = false;
    m_homeDecorSelectedIdx = -1;
    m_homeOperateMenuOpen = false;
    m_homeMoveArrowsVisible = false;
    m_homeTipOpen = false;
    m_homeReplaceItemIdx = -1;
    m_contestWordNum = 0;
    m_schoolWordNum = 0;
    m_honorCups = 0;
    m_honorMedals = 0;
    m_wordsLearned = 0;
    m_lsrWordStates.clear();
    m_nsrState = NsrState{};

    // Load default starter inventory from pe/ini/loadRess/<species>/resData
    m_inventory.clear();
    std::vector<ResSaveEntry> resEntries;
    SaveManager::loadResData(saveDir(), m_opts.rootDir + "/assets/pe", m_petSpecies, resEntries);
    for (const auto& e : resEntries) {
        if (e.num > 0) m_inventory.push_back(InventorySlot{e.id, e.num});
    }

    m_taskDb.reset(saveDir());
    m_hasLoadedPet = true;
    saveAllState();

    m_nicknameEditing = false;
    m_recreateConfirmOpen = false;
    m_propPressedBtn = -1;
    m_scene = SceneKind::PropertyList;
    updateWindowTitle();
}

bool App::loadFullSave() {
    PetSaveData d;
    if (!SaveManager::loadPetData(saveDir(), d)) {
        return false;
    }

    m_petSpecies = d.petId;
    m_petNameUtf8 = d.nicknameUtf8;
    m_petVocation = d.vocation;
    m_petLevel = d.level;
    m_petMaxLevel = d.maxLevel;
    m_petStrength = d.strength;
    m_petWisdom = d.wisdom;
    m_petAgility = d.agility;
    m_petExp = d.exp;
    m_playerGold = d.money;
    m_petEnergy = d.energy;
    m_petMaxEnergy = d.maxEnergy;
    m_petHunger = d.hunger;
    m_petMaxHunger = d.maxHunger;
    m_petCleanness = d.cleanness;
    m_petMaxCleanness = d.maxCleanness;
    m_petHealth = d.health;
    m_petMaxHealth = d.maxHealth;
    m_petDear = d.friendly;
    m_petMaxDear = d.maxFriendly;
    m_petMood = d.mood;
    m_petMaxMood = d.maxMood;
    m_petPotential = d.potential;
    m_petPotentialUsed = d.potentialUsed;
    m_petBirth = d.birth;
    m_petLastSave = d.lastSave;

    loadPetSprites(m_petSpecies);

    if (m_petLastSave[0] >= 2000) {
        std::tm lt{};
        lt.tm_year = m_petLastSave[0] - 1900;
        lt.tm_mon = std::clamp(m_petLastSave[1] - 1, 0, 11);
        lt.tm_mday = std::clamp(m_petLastSave[2], 1, 31);
        lt.tm_hour = std::clamp(m_petLastSave[3], 0, 23);
        lt.tm_min = std::clamp(m_petLastSave[4], 0, 59);
        lt.tm_sec = std::clamp(m_petLastSave[5], 0, 59);
        lt.tm_isdst = -1;
        std::time_t savedT = std::mktime(&lt);
        std::time_t nowT = std::time(nullptr);
        if (savedT > 0 && nowT > savedT) {
            applyOfflineDecay(static_cast<int64_t>(nowT - savedT));
        }
    }
    m_statDecayTimer = 0.0;

    m_inventory.clear();
    std::vector<ResSaveEntry> resEntries;
    if (SaveManager::loadResData(saveDir(), m_opts.rootDir + "/assets/pe", m_petSpecies, resEntries)) {
        for (const auto& e : resEntries) {
            if (e.num > 0) m_inventory.push_back(InventorySlot{e.id, e.num});
        }
    }

    SaveManager::loadArmsData(saveDir(), m_equippedArms);

    m_homeItems = m_defaultHomeItems;
    std::vector<HomeSaveEntry> homeEntries;
    if (SaveManager::loadHomeData(saveDir(), homeEntries) && !homeEntries.empty()) {
        std::vector<HomeItemDef> loadedHome;
        loadedHome.reserve(homeEntries.size());
        for (const auto& he : homeEntries) {
            HomeItemDef hi;
            hi.id = he.id;
            hi.room = he.room;
            hi.roomX = he.x;
            hi.roomY = he.y;
            bool filled = false;
            auto it = m_items.find(he.id);
            if (it != m_items.end() && it->second.pictureId > 0) {
                hi.nameUtf8 = it->second.nameUtf8;
                hi.position = it->second.position;
                hi.moved = it->second.moved;
                hi.functionId = it->second.functionId;
                hi.cleanness = it->second.cleanness;
                hi.bloodPerSec = it->second.bloodPerSec;
                hi.pictureId = it->second.pictureId;
                hi.iconId = it->second.iconId;
                filled = true;
            }
            if (!filled) {
                for (const auto& defHi : m_defaultHomeItems) {
                    if (defHi.id == he.id) {
                        hi.nameUtf8 = defHi.nameUtf8;
                        hi.position = defHi.position;
                        hi.moved = defHi.moved;
                        hi.functionId = defHi.functionId;
                        hi.cleanness = defHi.cleanness;
                        hi.bloodPerSec = defHi.bloodPerSec;
                        hi.pictureId = defHi.pictureId;
                        hi.iconId = defHi.iconId;
                        filled = true;
                        break;
                    }
                }
            }
            if (filled) {
                loadedHome.push_back(std::move(hi));
            }
        }
        if (!loadedHome.empty()) {
            m_homeItems = std::move(loadedHome);
        }
    }

    m_taskDb.open(saveDir());
    if (SaveManager::loadNsrFile(saveDir(), m_nsrState)) {
        m_contestWordNum = m_nsrState.contestWordNum;
        m_schoolWordNum = m_nsrState.schoolWordNum;
        int libIdx = std::clamp(m_nsrState.defaultLibId - 1, 0,
                                std::max(0, static_cast<int>(m_nsrState.libPaths.size()) - 1));
        if (!m_nsrState.libPaths.empty() && !m_nsrState.libPaths[static_cast<size_t>(libIdx)].empty()) {
            const std::string& savedRel = m_nsrState.libPaths[static_cast<size_t>(libIdx)];
            if (savedRel != m_activeLibRelPath) {
                CwjlDict nextDict;
                if (nextDict.load(resolveDictPath(savedRel))) {
                    m_dict = std::move(nextDict);
                    m_activeLibRelPath = savedRel;
                }
            }
        }
    } else {
        m_nsrState = NsrState{};
        m_contestWordNum = 0;
        m_schoolWordNum = 0;
    }
    m_honorCups = std::min(10, m_contestWordNum / 500);
    m_honorMedals = std::min(27, m_schoolWordNum / 200);

    SaveManager::loadLsrFile(saveDir(), static_cast<int>(m_dict.maxWordId()), m_lsrWordStates, m_activeLibRelPath);
    m_wordsLearned = static_cast<int>(m_lsrWordStates.size());

    m_hasLoadedPet = true;
    m_nicknameEditing = false;
    m_recreateConfirmOpen = false;
    m_propPressedBtn = -1;
    return true;
}

void App::savePetAndStudyState() {
    PetSaveData d;
    d.version = 11;
    d.petId = m_petSpecies;
    d.nicknameUtf8 = m_petNameUtf8;
    d.vocation = m_petVocation;
    d.birth = m_petBirth;
    d.energy = m_petEnergy;
    d.strength = m_petStrength;
    d.wisdom = m_petWisdom;
    d.agility = m_petAgility;
    d.exp = m_petExp;
    d.level = m_petLevel;
    d.maxLevel = m_petMaxLevel;
    d.money = m_playerGold;
    d.hunger = m_petHunger;
    d.cleanness = m_petCleanness;
    d.health = m_petHealth;
    d.friendly = m_petDear;
    d.mood = m_petMood;
    d.maxEnergy = m_petMaxEnergy;
    d.maxHunger = m_petMaxHunger;
    d.maxCleanness = m_petMaxCleanness;
    d.maxHealth = m_petMaxHealth;
    d.maxFriendly = m_petMaxDear;
    d.maxMood = m_petMaxMood;
    d.lastSave = m_petLastSave;
    d.potential = m_petPotential;
    d.potentialUsed = m_petPotentialUsed;
    SaveManager::savePetData(saveDir(), d);
    m_petLastSave = d.lastSave;

    m_nsrState.contestWordNum = m_contestWordNum;
    m_nsrState.schoolWordNum = m_schoolWordNum;
    SaveManager::saveNsrFile(saveDir(), m_nsrState);
    SaveManager::saveLsrFile(saveDir(), static_cast<int>(m_dict.maxWordId()), m_lsrWordStates, m_activeLibRelPath);
}

void App::saveAllState() {
    savePetAndStudyState();

    std::vector<ResSaveEntry> resEntries;
    resEntries.reserve(m_inventory.size());
    for (const auto& s : m_inventory) {
        if (s.count > 0) {
            resEntries.push_back(ResSaveEntry{s.itemId, 0, s.count});
        }
    }
    SaveManager::saveResData(saveDir(), resEntries);
    SaveManager::saveArmsData(saveDir(), m_equippedArms);

    std::vector<HomeSaveEntry> homeEntries;
    homeEntries.reserve(m_homeItems.size());
    for (const auto& hi : m_homeItems) {
        homeEntries.push_back(HomeSaveEntry{hi.id, hi.roomX, hi.roomY, hi.room});
    }
    SaveManager::saveHomeData(saveDir(), homeEntries);
    m_taskDb.save(saveDir());
}

void App::updateWindowTitle() {
    if (!m_window) return;
    std::string title = "Pet Evolution (320x240 x" + std::to_string(m_scale) + ")";
    if (m_scene == SceneKind::StartMenu) {
        title += " - Start Menu";
    } else if (m_scene == SceneKind::VideoPlayer) {
        title += " - " + (m_videoTitle.empty() ? std::string("Video") : m_videoTitle);
    } else if (m_scene == SceneKind::HelpViewer) {
        title += " - " + m_helpName;
    } else if (m_scene == SceneKind::CreateTip) {
        title += " - 剧情介绍";
    } else if (m_scene == SceneKind::CreateSelf) {
        title += " - 选择宠物";
    } else if (m_scene == SceneKind::CreateRecommend) {
        title += " - 推荐领养";
    } else if (m_scene == SceneKind::PropertyList) {
        title += " - 宠物档案";
    } else if (m_scene == SceneKind::NwfViewer) {
        title += " - 新手引导";
    } else if (m_scene == SceneKind::HomeRoom) {
        const char* rname = (m_homeRoomIdx == 0) ? "浴室" : (m_homeRoomIdx == 1) ? "客厅" : "卧室";
        title += std::string(" - 宠物之家 [") + rname + "]";
    } else if (m_scene == SceneKind::MapView) {
        title += " - Map " + std::to_string(m_currentMapId) + " [" + m_map.mapNameUtf8 + "]";
    }
    if (m_muted) title += " [Muted]";
    SDL_SetWindowTitle(m_window, title.c_str());
}

void App::closeActiveOverlay() {
    bool wasHospital = (m_hudOverlay == HudOverlay::HospitalPreview);
    bool wasMiniGame = (m_hudOverlay == HudOverlay::MiniGame);
    bool wasLibrary = (m_hudOverlay == HudOverlay::LibraryPreview);
    m_hudOverlay = HudOverlay::None;
    m_statusShapeOpen = false;
    m_statusShapePressedBtn = -1;
    m_statusPressedBtn = -1;
    m_shopScrollDragSide = -1;
    m_shopDropdownTab = -1;
    m_shopInfoTimer = 0.0;
    m_backpackDropdownTab = -1;
    m_backpackModal = BackpackModal::None;
    m_backpackModalItemId = 0;
    m_backpackEquipSlot = -1;
    m_homeReplaceItemIdx = -1;
    m_npcDialogLines.clear();
    m_npcDialogPageStart = 0;
    if (wasLibrary) {
        closeLibraryWordCard();
        m_libSoftKeyOpen = false;
        m_libScrollDragging = false;
        SDL_StopTextInput();
    }
    if (wasMiniGame) {
        m_miniGames.close();
        if (m_audioReady && Mix_PausedMusic() && !m_muted) {
            Mix_ResumeMusic();
        }
    }
    if (wasHospital) {
        if (m_scene == SceneKind::MapView && !m_map.musicFile.empty()) {
            playBgm(m_map.musicFile);
        } else if (m_scene == SceneKind::HomeRoom) {
            playBgm(kHomeBgm);
        }
    }
}

void App::activateStartButton(size_t index, bool& running) {
    if (index >= m_startButtons.size()) return;
    const std::string& id = m_startButtons[index].id;
    if (id == "start") {
        if (loadFullSave()) {
            m_scene = SceneKind::PropertyList;
            updateWindowTitle();
        } else {
            SaveManager::deleteAllSaveFiles(saveDir());
            m_hasLoadedPet = false;
            openCreateTip();
        }
    } else if (id == "help") {
        enterHelpScreen("icons/main_hlp.jpg");
    } else if (id == "developer") {
        if (!startVideo("demo.avi", "\xE6\xBC\x94\xE7\xA4\xBA\xE5\x8A\xA8\xE7\x94\xBB", SceneKind::StartMenu)) {
            enterHelpScreen("icons/main_developer.jpg");
        }
    } else if (id == "animation") {
        if (!startVideo("head_movie.avi", "\xE5\xBC\x80\xE5\x9C\xBA\xE5\x8A\xA8\xE7\x94\xBB", SceneKind::StartMenu)) {
            enterHelpScreen("icons/main_playmethod.jpg");
        }
    } else if (id == "sysset") {
        openSystemSet();
    } else if (id == "quit") {
        running = false;
    }
}

void App::handleKeyAction(KeyAction act, SDL_Keycode rawKey, bool& running) {
    if (act == KeyAction::Sound) {
        m_muted = !m_muted;
        applyAudioVolume();
        return;
    }
    if (act == KeyAction::VolUp && m_audioReady) {
        m_volume = std::min(MIX_MAX_VOLUME, m_volume + 16);
        applyAudioVolume();
        return;
    }
    if (act == KeyAction::VolDown && m_audioReady) {
        m_volume = std::max(0, m_volume - 16);
        applyAudioVolume();
        return;
    }
    if (act == KeyAction::Power) {
        running = false;
        return;
    }

    if (m_helpPopup.handleKeyDown(rawKey)) {
        return;
    }

    if (m_sysSetOpen) {
        if (rawKey == SDLK_ESCAPE) {
            if (m_sysSetNoDemoMsgOpen) {
                m_sysSetNoDemoMsgOpen = false;
            } else {
                m_sysSetOpen = false;
                if (!m_opts.smokeTest) SaveManager::saveSysEnv(saveDir(), !m_muted, m_volume);
            }
        }
        return;
    }

    if (m_selectLibOpen) {
        int n = static_cast<int>(m_libCandidates.size());
        if (rawKey == SDLK_UP || rawKey == SDLK_w) {
            if (m_selectLibIdx > 0) --m_selectLibIdx;
            if (m_selectLibIdx < m_selectLibScroll) m_selectLibScroll = m_selectLibIdx;
        } else if (rawKey == SDLK_DOWN || rawKey == SDLK_s) {
            if (m_selectLibIdx + 1 < n) ++m_selectLibIdx;
            if (m_selectLibIdx >= m_selectLibScroll + 5) m_selectLibScroll = m_selectLibIdx - 4;
        } else if (rawKey == SDLK_RETURN || rawKey == SDLK_KP_ENTER) {
            if (m_selectLibIdx >= 0 && m_selectLibIdx < n) {
                switchActiveTextbook(m_libCandidates[static_cast<size_t>(m_selectLibIdx)].relPath);
                m_selectLibOpen = false;
            }
        } else if (rawKey == SDLK_ESCAPE) {
            m_selectLibOpen = false;
        }
        return;
    }

    if ((m_scene == SceneKind::HomeRoom || m_scene == SceneKind::MapView) &&
        m_hudOverlay == HudOverlay::MiniGame) {
        m_miniGames.handleKeyDown(rawKey);
        return;
    }

    if (m_scene == SceneKind::VideoPlayer) {
        if (act == KeyAction::Escape || act == KeyAction::Enter || rawKey == SDLK_SPACE) {
            finishVideo();
        }
        return;
    }

    if (m_scene == SceneKind::StartMenu) {
        if (act == KeyAction::Left || act == KeyAction::Right) m_focusedBtn ^= 1;
        else if (act == KeyAction::Up) m_focusedBtn = (m_focusedBtn + 4) % 6;
        else if (act == KeyAction::Down) m_focusedBtn = (m_focusedBtn + 2) % 6;
        else if (act == KeyAction::Enter) activateStartButton(static_cast<size_t>(m_focusedBtn), running);
        else if (act == KeyAction::Escape) running = false;
        return;
    }

    if (m_scene == SceneKind::HelpViewer) {
        if (act == KeyAction::Escape || act == KeyAction::Enter) {
            m_scene = SceneKind::StartMenu;
            updateWindowTitle();
        }
        return;
    }

    if (m_scene == SceneKind::NwfViewer) {
        if (act == KeyAction::Escape) {
            finishNwf();
        } else if (act == KeyAction::Left || act == KeyAction::Up) {
            m_nwfPlayer.prevPage();
        } else if (act == KeyAction::Right || act == KeyAction::Down ||
                   act == KeyAction::Enter || rawKey == SDLK_SPACE) {
            if (!m_nwfPlayer.nextPage()) finishNwf();
        }
        return;
    }

    if (m_scene == SceneKind::CreateTip) {
        int maxScroll = std::max(0, static_cast<int>(m_createTipLines.size()) * kCreateTipLineH - kCreateTipBoxH);
        if (act == KeyAction::Escape) {
            m_scene = SceneKind::StartMenu;
            playBgm(kStartMenuBgm);
            updateWindowTitle();
        } else if (act == KeyAction::Up) {
            m_createTipAutoScroll = false;
            m_createTipScrollPx = std::max(0.0, m_createTipScrollPx - kCreateTipLineH);
        } else if (act == KeyAction::Down) {
            m_createTipAutoScroll = false;
            m_createTipScrollPx = std::min(static_cast<double>(maxScroll), m_createTipScrollPx + kCreateTipLineH);
        }
        return;
    }

    if (m_scene == SceneKind::CreateSelf) {
        if (act == KeyAction::Escape) {
            openCreateTip();
        } else if (act == KeyAction::Left && m_createSelfPetId > 1) {
            --m_createSelfPetId;
        } else if (act == KeyAction::Right && m_createSelfPetId < 3) {
            ++m_createSelfPetId;
        } else if (act == KeyAction::Enter) {
            createNewPetAndSave(m_createSelfPetId);
        }
        return;
    }

    if (m_scene == SceneKind::CreateRecommend) {
        if (act == KeyAction::Escape) {
            openCreateTip();
        } else if (act == KeyAction::Enter) {
            int sum = 0;
            for (size_t i = 0; i < 4; ++i) {
                sum += kRecommendGroups[i].values[static_cast<size_t>(m_recIndices[i])];
            }
            int petId = (sum < 11) ? 1 : (sum < 19 ? 2 : 3);
            createNewPetAndSave(petId);
        }
        return;
    }

    if (m_scene == SceneKind::PropertyList) {
        if (m_nicknameEditing) {
            if (rawKey == SDLK_BACKSPACE && !m_nicknameEditBuf.empty()) {
                popUtf8Codepoint(m_nicknameEditBuf);
            } else if (act == KeyAction::Enter) {
                if (!m_nicknameEditBuf.empty()) {
                    m_petNameUtf8 = m_nicknameEditBuf;
                    if (m_hasLoadedPet && !m_opts.smokeTest) savePetAndStudyState();
                }
                m_nicknameEditing = false;
                SDL_StopTextInput();
            } else if (act == KeyAction::Escape) {
                m_nicknameEditing = false;
                SDL_StopTextInput();
            }
            return;
        }
        if (m_recreateConfirmOpen) {
            if (act == KeyAction::Escape) m_recreateConfirmOpen = false;
            return;
        }
        if (act == KeyAction::Escape) {
            if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
            m_scene = SceneKind::StartMenu;
            playBgm(kStartMenuBgm);
            updateWindowTitle();
        } else if (act == KeyAction::Enter) {
            enterHome(1, 55, 230);
        }
        return;
    }

    if (m_scene == SceneKind::HomeRoom || m_scene == SceneKind::MapView) {
        if (m_upgradeModal != UpgradeModal::None) {
            if (act == KeyAction::Enter || act == KeyAction::Escape) {
                if (m_upgradeModal == UpgradeModal::Congratulation) {
                    if (m_upgradeCanClose) m_upgradeModal = UpgradeModal::None;
                } else {
                    m_upgradeModal = UpgradeModal::None;
                }
            }
            return;
        }
        if (act == KeyAction::Menu) {
            if (m_hudOverlay != HudOverlay::None) closeActiveOverlay();
            else m_menuOpen = !m_menuOpen;
            return;
        }
        if (act == KeyAction::Escape) {
            if (m_hudOverlay == HudOverlay::BattlePreview) {
                return;
            }
            if (m_hudOverlay == HudOverlay::LibraryPreview) {
                if (m_libCardOpen) {
                    closeLibraryWordCard();
                } else if (m_libSoftKeyOpen) {
                    m_libSoftKeyOpen = false;
                } else {
                    closeActiveOverlay();
                }
                return;
            }
            if (m_hudOverlay == HudOverlay::PetStatus && m_statusShapeOpen) {
                m_statusShapeOpen = false;
                m_statusShapePressedBtn = -1;
            } else if (m_hudOverlay != HudOverlay::None) {
                closeActiveOverlay();
            } else if (m_menuOpen) {
                m_menuOpen = false;
            } else {
                m_scene = SceneKind::StartMenu;
                playBgm(kStartMenuBgm);
                updateWindowTitle();
            }
            return;
        }
        if (m_hudOverlay == HudOverlay::LibraryPreview && !m_libCardOpen) {
            int total = static_cast<int>(m_dict.azIndexTable().size());
            int maxS = std::max(0, total - 8);
            if (rawKey == SDLK_BACKSPACE) {
                if (!m_libSearchText.empty()) {
                    m_libSearchText.pop_back();
                    applyLibrarySearch();
                }
                return;
            } else if (rawKey == SDLK_UP) {
                if (m_libFocusIdx > 0) --m_libFocusIdx;
                if (m_libFocusIdx < m_libScroll) m_libScroll = m_libFocusIdx;
                return;
            } else if (rawKey == SDLK_DOWN) {
                if (m_libFocusIdx + 1 < total) ++m_libFocusIdx;
                if (m_libFocusIdx >= m_libScroll + 8) m_libScroll = std::min(maxS, m_libFocusIdx - 7);
                return;
            } else if (rawKey == SDLK_PAGEUP) {
                m_libScroll = std::max(0, m_libScroll - 8);
                m_libFocusIdx = m_libScroll;
                return;
            } else if (rawKey == SDLK_PAGEDOWN) {
                m_libScroll = std::min(maxS, m_libScroll + 8);
                m_libFocusIdx = std::min(std::max(0, total - 1), m_libScroll);
                return;
            } else if (rawKey == SDLK_RETURN || rawKey == SDLK_KP_ENTER) {
                if (m_libFocusIdx >= 0 && m_libFocusIdx < total) {
                    openLibraryWordCard(m_dict.getAZWordId(static_cast<size_t>(m_libFocusIdx)));
                }
                return;
            }
        }
        if (m_hudOverlay != HudOverlay::None) {
            if (act == KeyAction::Enter) {
                if (m_hudOverlay == HudOverlay::NpcDialog) {
                    advanceNpcDialog();
                } else if (m_hudOverlay == HudOverlay::QuickStatusTip) {
                    closeActiveOverlay();
                } else if (m_hudOverlay == HudOverlay::LibraryPreview && m_libCardOpen) {
                    closeLibraryWordCard();
                } else if (m_hudOverlay == HudOverlay::HomeDialog) {
                    int dtype = m_homeDialogType;
                    closeActiveOverlay();
                    m_homeDialogTimer = 0.0;
                    m_homeDialogInterval = 180.0;
                    if (dtype != 0) {
                        enterMap(2, 24, 19);
                    }
                } else if (m_hudOverlay == HudOverlay::ShopPreview) {
                    if (m_shopStage == ShopStage::Greeting || m_shopStage == ShopStage::TaskNotice) {
                        m_shopStage = ShopStage::Menu;
                    } else if (m_shopStage == ShopStage::Farewell) {
                        closeActiveOverlay();
                    } else if (m_shopStage == ShopStage::MoneyError || m_shopStage == ShopStage::HelpTip) {
                        m_shopStage = ShopStage::Catalog;
                    } else if (m_shopStage == ShopStage::BuyConfirm) {
                        handleShopClick(230, 212);
                    }
                } else if (m_hudOverlay == HudOverlay::HospitalPreview) {
                    if (m_hospitalStage == HospitalStage::Diagnose) {
                        m_hospitalStage = HospitalStage::Prescribe;
                    } else if (m_hospitalStage == HospitalStage::Prescribe) {
                        m_hospitalStage = HospitalStage::ConfirmPay;
                    } else if (m_hospitalStage == HospitalStage::HealthyMsg ||
                               m_hospitalStage == HospitalStage::HealedOk ||
                               m_hospitalStage == HospitalStage::PayFailed) {
                        closeActiveOverlay();
                    }
                }
            } else if (m_hudOverlay == HudOverlay::PetStatus) {
                if (m_statusShapeOpen) {
                    if (act == KeyAction::Left && m_statusShapeIdx > 1) --m_statusShapeIdx;
                    if (act == KeyAction::Right && m_statusShapeIdx < petPortraitStage()) ++m_statusShapeIdx;
                } else {
                    if (act == KeyAction::Left && m_statusPage > 1) --m_statusPage;
                    if (act == KeyAction::Right && m_statusPage < 3) ++m_statusPage;
                }
            } else if (m_hudOverlay == HudOverlay::Backpack) {
                if (act == KeyAction::Left && m_backpackPage > 0) --m_backpackPage;
                if (act == KeyAction::Right) {
                    auto bagSlots = getFilteredBagSub(m_backpackTab, m_backpackSubTab);
                    int maxPage = std::max(0, (static_cast<int>(bagSlots.size()) - 1) / 9);
                    if (m_backpackPage < maxPage) ++m_backpackPage;
                }
            } else if (m_hudOverlay == HudOverlay::TaskList) {
                if (act == KeyAction::Up && m_taskSelectedIdx > 0) {
                    --m_taskSelectedIdx;
                    refreshTaskHints();
                } else if (act == KeyAction::Down &&
                           m_taskSelectedIdx + 1 < static_cast<int>(m_taskListNames.size())) {
                    ++m_taskSelectedIdx;
                    refreshTaskHints();
                }
            }
            return;
        }
        if (m_scene == SceneKind::HomeRoom && m_homeDecorateMode) {
            if (m_homeMoveArrowsVisible) {
                if (act == KeyAction::Left) homeMoveSelected(-1);
                else if (act == KeyAction::Right) homeMoveSelected(+1);
            }
            return;
        }
        if (m_scene == SceneKind::MapView) {
            if (act == KeyAction::Up || act == KeyAction::Down ||
                act == KeyAction::Left || act == KeyAction::Right) {
                m_walkPath.clear();
                m_pendingAction = PendingMapAction{};
            }
        } else if (m_scene == SceneKind::HomeRoom) {
            if (act == KeyAction::Up || act == KeyAction::Down ||
                act == KeyAction::Left || act == KeyAction::Right) {
                m_homeWalking = false;
                m_homeWalkWaypoints.clear();
                m_homePendingAction = PendingHomeAction{};
            }
        }
    }
}

void App::handleMouseMove(int lx, int ly) {
    m_mouseLogicalX = lx;
    m_mouseLogicalY = ly;
    if (m_helpPopup.handleMouseMove(lx, ly)) return;
    if (m_sysSetOpen) return;
    if (m_selectLibOpen) {
        if (m_selectLibScrollDragging) {
            int maxS = std::max(0, static_cast<int>(m_libCandidates.size()) - 5);
            int span = std::max(1, 165 - 111 - 24);
            int rel = std::clamp(ly - m_selectLibScrollGrabY - 111, 0, span);
            m_selectLibScroll = (maxS > 0) ? (rel * maxS + span / 2) / span : 0;
        }
        return;
    }
    if ((m_scene == SceneKind::HomeRoom || m_scene == SceneKind::MapView) &&
        m_hudOverlay == HudOverlay::LibraryPreview) {
        if (m_libScrollDragging) {
            int total = static_cast<int>(m_dict.azIndexTable().size());
            int maxS = std::max(0, total - 8);
            int span = 105; // y=71..176
            int rel = std::clamp(ly - m_libScrollGrabY - 71, 0, span);
            m_libScroll = (maxS > 0) ? (rel * maxS + span / 2) / span : 0;
        }
        return;
    }
    if ((m_scene == SceneKind::HomeRoom || m_scene == SceneKind::MapView) &&
        m_hudOverlay == HudOverlay::MiniGame) {
        m_miniGames.handleMouseMove(lx, ly);
        return;
    }
    if (m_shopScrollDragSide >= 0) {
        if (m_hudOverlay == HudOverlay::ShopPreview && m_shopStage == ShopStage::Catalog) {
            if (m_shopScrollDragSide == 0) {
                int maxRow = shopCatalogMaxRow(getShopCatalogIds(m_shopTab, m_shopSubTab).size());
                m_shopCatalogRow = shopRowForThumbY(ly - m_shopScrollDragGrabY, maxRow);
            } else {
                int maxRow = shopBagMaxRow(getFilteredBag(m_shopTab, m_shopSubTab).size());
                m_shopBagRow = shopRowForThumbY(ly - m_shopScrollDragGrabY, maxRow);
            }
            return;
        }
        m_shopScrollDragSide = -1;
    }

    if (m_scene == SceneKind::StartMenu) {
        for (size_t i = 0; i < m_startButtons.size(); ++i) {
            const auto& b = m_startButtons[i];
            if (hitRect(lx, ly, b.x, b.y, b.w, b.h)) {
                m_focusedBtn = static_cast<int>(i);
                break;
            }
        }
        return;
    }

    if (m_scene == SceneKind::CreateTip && m_createTipDraggingScroll) {
        int maxScroll = std::max(0, static_cast<int>(m_createTipLines.size()) * kCreateTipLineH - kCreateTipBoxH);
        int travel = kCreateTipScrollTrackH - kCreateTipSliderH;
        if (maxScroll > 0 && travel > 0) {
            int offset = std::clamp(ly - m_createTipDragGrabY - kCreateTipScrollTrackY, 0, travel);
            m_createTipScrollPx = static_cast<double>(offset) * maxScroll / travel;
        }
        return;
    }
}

void App::handleMouseDown(int lx, int ly) {
    m_mouseLogicalX = lx;
    m_mouseLogicalY = ly;
    if (m_helpPopup.handleMouseDown(lx, ly)) return;
    if (m_sysSetOpen) {
        if (m_sysSetNoDemoMsgOpen) {
            m_sysSetNoDemoClosePressed = hitRect(lx, ly, 229, 79, 20, 20);
        }
        return;
    }
    if (m_selectLibOpen) {
        if (hitRect(lx, ly, 272, 111, 18, 54)) {
            int maxS = std::max(0, static_cast<int>(m_libCandidates.size()) - 5);
            int span = std::max(1, 165 - 111 - 24);
            int thumbY = 111 + ((maxS > 0) ? (m_selectLibScroll * span) / maxS : 0);
            m_selectLibScrollDragging = true;
            m_selectLibScrollGrabY = (ly >= thumbY && ly < thumbY + 24) ? (ly - thumbY) : 12;
            handleMouseMove(lx, ly);
        }
        return;
    }
    if ((m_scene == SceneKind::HomeRoom || m_scene == SceneKind::MapView) &&
        m_hudOverlay == HudOverlay::LibraryPreview) {
        m_libPressedBtn = -1;
        if (!m_libCardOpen) {
            if (hitRect(lx, ly, 217, 13, 25, 25)) m_libPressedBtn = 0;
            else if (hitRect(lx, ly, 252, 13, 25, 25)) m_libPressedBtn = 1;
            else if (hitRect(lx, ly, 283, 13, 25, 25)) m_libPressedBtn = 2;
            else if (hitRect(lx, ly, 287, 71, 20, 129)) {
                int total = static_cast<int>(m_dict.azIndexTable().size());
                int maxS = std::max(0, total - 8);
                int thumbY = 71 + ((maxS > 0) ? (m_libScroll * 105) / maxS : 0);
                m_libScrollDragging = true;
                m_libScrollGrabY = (ly >= thumbY && ly < thumbY + 24) ? (ly - thumbY) : 12;
                handleMouseMove(lx, ly);
            }
        }
        return;
    }
    if ((m_scene == SceneKind::HomeRoom || m_scene == SceneKind::MapView) &&
        m_hudOverlay == HudOverlay::MiniGame) {
        m_miniGames.handleMouseDown(lx, ly);
        return;
    }
    if ((m_scene == SceneKind::HomeRoom || m_scene == SceneKind::MapView) &&
        m_hudOverlay == HudOverlay::ShopPreview && m_shopStage == ShopStage::Catalog) {
        for (int side = 0; side < 2; ++side) {
            int barX = (side == 0) ? kShopLeftScrollX : kShopRightScrollX;
            if (hitRect(lx, ly, barX, kShopScrollTrackY, kShopScrollW, kShopScrollTrackH)) {
                int maxRow = (side == 0)
                                 ? shopCatalogMaxRow(getShopCatalogIds(m_shopTab, m_shopSubTab).size())
                                 : shopBagMaxRow(getFilteredBag(m_shopTab, m_shopSubTab).size());
                int& curRow = (side == 0) ? m_shopCatalogRow : m_shopBagRow;
                int thumbY = shopThumbYForRow(curRow, maxRow);
                m_shopScrollDragSide = side;
                if (ly >= thumbY && ly < thumbY + kShopThumbH) {
                    m_shopScrollDragGrabY = ly - thumbY;
                } else {
                    m_shopScrollDragGrabY = kShopThumbH / 2;
                    curRow = shopRowForThumbY(ly - m_shopScrollDragGrabY, maxRow);
                }
                return;
            }
        }
    }

    if (m_scene == SceneKind::StartMenu) {
        m_pressedBtn = -1;
        for (size_t i = 0; i < m_startButtons.size(); ++i) {
            const auto& b = m_startButtons[i];
            if (hitRect(lx, ly, b.x, b.y, b.w, b.h)) {
                m_focusedBtn = static_cast<int>(i);
                m_pressedBtn = static_cast<int>(i);
                break;
            }
        }
        return;
    }

    if (m_scene == SceneKind::CreateTip) {
        m_createTipPressedBtn = -1;
        if (hitRect(lx, ly, 19, 201, 87, 26)) m_createTipPressedBtn = 0;
        else if (hitRect(lx, ly, 116, 201, 87, 26)) m_createTipPressedBtn = 1;
        else if (hitRect(lx, ly, 214, 201, 87, 26)) m_createTipPressedBtn = 2;
        else if (hitRect(lx, ly, kCreateTipScrollX, kCreateTipScrollTrackY, 16, kCreateTipScrollTrackH)) {
            m_createTipAutoScroll = false;
            int maxScroll = std::max(0, static_cast<int>(m_createTipLines.size()) * kCreateTipLineH - kCreateTipBoxH);
            int travel = kCreateTipScrollTrackH - kCreateTipSliderH;
            int sliderY = kCreateTipScrollTrackY +
                          ((maxScroll > 0) ? static_cast<int>(std::lround(m_createTipScrollPx * travel / maxScroll)) : 0);
            m_createTipDraggingScroll = true;
            if (ly >= sliderY && ly < sliderY + kCreateTipSliderH) {
                m_createTipDragGrabY = ly - sliderY;
            } else {
                m_createTipDragGrabY = kCreateTipSliderH / 2;
                int offset = std::clamp(ly - m_createTipDragGrabY - kCreateTipScrollTrackY, 0, travel);
                if (maxScroll > 0 && travel > 0) {
                    m_createTipScrollPx = static_cast<double>(offset) * maxScroll / travel;
                }
            }
        }
        return;
    }

    if (m_scene == SceneKind::CreateSelf) {
        m_createSelfPressedBtn = -1;
        if (hitRect(lx, ly, 6, 85, 20, 42)) m_createSelfPressedBtn = 0;
        else if (hitRect(lx, ly, 294, 85, 20, 42)) m_createSelfPressedBtn = 1;
        else if (hitRect(lx, ly, 50, 203, 62, 26)) m_createSelfPressedBtn = 2;
        else if (hitRect(lx, ly, 206, 203, 62, 26)) m_createSelfPressedBtn = 3;
        return;
    }

    if (m_scene == SceneKind::CreateRecommend) {
        m_recPressedBtn = -1;
        if (hitRect(lx, ly, 50, 202, 65, 26)) m_recPressedBtn = 0;
        else if (hitRect(lx, ly, 206, 202, 65, 26)) m_recPressedBtn = 1;
        return;
    }

    if (m_scene == SceneKind::PropertyList) {
        m_propPressedBtn = -1;
        if (m_recreateConfirmOpen) {
            if (hitRect(lx, ly, 91, 153, 62, 26)) m_propPressedBtn = 10;
            else if (hitRect(lx, ly, 164, 153, 62, 26)) m_propPressedBtn = 11;
            return;
        }
        if (hitRect(lx, ly, 279, 24, 22, 22)) m_propPressedBtn = 0;
        else if (hitRect(lx, ly, 18, 201, 87, 26)) m_propPressedBtn = 1;
        else if (hitRect(lx, ly, 116, 201, 87, 26)) m_propPressedBtn = 2;
        else if (hitRect(lx, ly, 214, 201, 87, 26)) m_propPressedBtn = 3;
        return;
    }

    if (m_scene == SceneKind::HomeRoom || m_scene == SceneKind::MapView) {
        if (m_upgradeModal != UpgradeModal::None) {
            m_upgradeTipQuitPressed = (m_upgradeModal != UpgradeModal::Congratulation &&
                                       hitRect(lx, ly, 242, 58, 21, 21));
            return;
        }
        m_menuBtnPressed = false;
        m_menuPressedIdx = -1;
        m_statusShapePressedBtn = -1;
        m_statusPressedBtn = -1;
        if (m_hudOverlay == HudOverlay::BattlePreview) {
            if (m_encTipOpen) {
                m_encTipClosePressed = hitRect(lx, ly, 229, 79, 20, 20);
            }
            return;
        }
        if (m_hudOverlay == HudOverlay::PetStatus) {
            if (m_statusShapeOpen) {
                if (hitRect(lx, ly, 230, 61, 20, 20)) m_statusShapePressedBtn = 0;
                else if (hitRect(lx, ly, 47, 104, 17, 33) && m_statusShapeIdx > 1) m_statusShapePressedBtn = 1;
                else if (hitRect(lx, ly, 257, 104, 17, 33) && m_statusShapeIdx < petPortraitStage()) m_statusShapePressedBtn = 2;
            } else if (m_statusPage == 3 && m_petPotential > 0) {
                if (hitRect(lx, ly, 282, 50, 20, 20)) m_statusPressedBtn = 0;
                else if (hitRect(lx, ly, 282, 82, 20, 20)) m_statusPressedBtn = 1;
                else if (hitRect(lx, ly, 282, 113, 20, 20)) m_statusPressedBtn = 2;
                else if (hitRect(lx, ly, 172, 148, 124, 27)) m_statusPressedBtn = 3;
            }
            return;
        }
        if (m_hudOverlay == HudOverlay::None) {
            bool isHome = (m_scene == SceneKind::HomeRoom);
            if (isHome && m_homeDecorateMode) {
                return;
            }
            int btnX = isHome ? kHomeMenuBtnX : kMapMenuBtnX;
            int btnY = isHome ? kHomeMenuBtnY : kMapMenuBtnY;
            if (hitRect(lx, ly, btnX, btnY, kMenuBtnW, kMenuBtnH)) {
                m_menuBtnPressed = true;
                return;
            }
            if (m_menuOpen) {
                int barX = isHome ? kHomePopBarX : kMapPopBarX;
                int barY = isHome ? kHomePopBarY : kMapPopBarY;
                int slot = 0;
                for (size_t i = 0; i < m_popMenuButtons.size(); ++i) {
                    if (!isHome && i == 2) continue;
                    int bx = barX + slot * kPopItemW;
                    if (hitRect(lx, ly, bx, barY, kPopItemW, kPopItemH)) {
                        m_menuPressedIdx = static_cast<int>(i);
                        return;
                    }
                    ++slot;
                }
            }
        }
    }
}

void App::handleShopClick(int lx, int ly) {
    if (m_shopStage == ShopStage::Greeting || m_shopStage == ShopStage::TaskNotice) {
        m_shopStage = ShopStage::Menu;
        return;
    }
    if (m_shopStage == ShopStage::Farewell) {
        closeActiveOverlay();
        return;
    }
    if (m_shopStage == ShopStage::MoneyError || m_shopStage == ShopStage::HelpTip) {
        m_shopStage = ShopStage::Catalog;
        return;
    }
    if (m_shopStage == ShopStage::Menu) {
        if (hitRect(lx, ly, 12, 161, 60, 20)) {
            m_shopStage = ShopStage::Catalog;
            m_shopSubTab = 0;
            m_shopDropdownTab = -1;
            m_shopCatalogRow = 0;
            m_shopBagRow = 0;
            m_shopScrollDragSide = -1;
            m_shopInfoTimer = 0.0;
            m_shopFeedbackUtf8.clear();
            auto catIds = getShopCatalogIds(m_shopTab, m_shopSubTab);
            m_shopSelectIsBag = false;
            m_shopSelectedItemId = catIds.empty() ? 0 : catIds.front();
        } else if (hitRect(lx, ly, 12, 182, 60, 20)) {
            m_shopStage = ShopStage::TaskNotice;
        } else if (hitRect(lx, ly, 12, 202, 60, 20) || hitRect(lx, ly, 285, 5, 25, 25)) {
            m_shopStage = ShopStage::Farewell;
        }
        return;
    }
    if (m_shopStage == ShopStage::BuyConfirm) {
        if (hitRect(lx, ly, 146, 202, 20, 20)) {
            if (m_shopBuyQty > 1) --m_shopBuyQty;
        } else if (hitRect(lx, ly, 190, 202, 20, 20)) {
            if (m_shopBuyQty < 99) ++m_shopBuyQty;
        } else if (hitRect(lx, ly, 211, 202, 42, 20)) {
            auto it = m_items.find(m_shopSelectedItemId);
            if (it == m_items.end()) {
                m_shopStage = ShopStage::Catalog;
                return;
            }
            int total = it->second.price * m_shopBuyQty;
            if (m_playerGold < total) {
                m_shopStage = ShopStage::MoneyError;
            } else {
                m_playerGold -= total;
                addInventoryItem(m_shopSelectedItemId, m_shopBuyQty);
                m_shopFeedbackUtf8 = "购买了 " + it->second.nameUtf8 + " x" + std::to_string(m_shopBuyQty);
                m_shopStage = ShopStage::Catalog;
            }
        } else if (hitRect(lx, ly, 254, 202, 42, 20)) {
            m_shopStage = ShopStage::Catalog;
        }
        return;
    }

    // ShopStage::Catalog (VarietyShop)
    if (m_shopDropdownTab >= 0) {
        const int ddX = (m_shopDropdownTab == 0) ? 16 : ((m_shopDropdownTab == 1) ? 60 : 102);
        const int ddCount = (m_shopDropdownTab == 1) ? 4 : 3;
        bool handled = false;
        for (int s = 0; s < ddCount; ++s) {
            if (hitRect(lx, ly, ddX, 24 + s * 18, 39, 18)) {
                m_shopTab = m_shopDropdownTab;
                m_shopSubTab = s + 1;
                m_shopCatalogRow = 0;
                m_shopBagRow = 0;
                m_shopScrollDragSide = -1;
                m_shopInfoTimer = 0.0;
                m_shopFeedbackUtf8.clear();
                auto catIds = getShopCatalogIds(m_shopTab, m_shopSubTab);
                m_shopSelectIsBag = false;
                m_shopSelectedItemId = catIds.empty() ? 0 : catIds.front();
                handled = true;
                break;
            }
        }
        m_shopDropdownTab = -1;
        if (handled) return;
    }

    if (hitRect(lx, ly, 263, 5, 20, 20)) {
        if (m_shopInfoTimer <= 0.0) {
            openHelpPopup("[杂货铺]");
        }
        return;
    }
    if (hitRect(lx, ly, 285, 5, 20, 20)) {
        if (m_hasLoadedPet && !m_opts.smokeTest) savePetAndStudyState();
        m_shopStage = ShopStage::Menu;
        return;
    }

    // Category tabs: 消耗(15,5,42,20) / 装饰(58,5,42,20) / 装备(101,5,42,20)
    static constexpr int tabXs[3] = {15, 58, 101};
    for (int t = 0; t < 3; ++t) {
        if (hitRect(lx, ly, tabXs[t], 5, 42, 20)) {
            if (m_shopTab == t) {
                m_shopDropdownTab = (m_shopDropdownTab == t) ? -1 : t;
            } else {
                m_shopTab = t;
                m_shopSubTab = 0;
                m_shopDropdownTab = t;
                m_shopCatalogRow = 0;
                m_shopBagRow = 0;
                m_shopScrollDragSide = -1;
                m_shopInfoTimer = 0.0;
                m_shopFeedbackUtf8.clear();
                auto catIds = getShopCatalogIds(m_shopTab, m_shopSubTab);
                m_shopSelectIsBag = false;
                m_shopSelectedItemId = catIds.empty() ? 0 : catIds.front();
            }
            return;
        }
    }

    auto catIds = getShopCatalogIds(m_shopTab, m_shopSubTab);
    auto bagSlots = getFilteredBag(m_shopTab, m_shopSubTab);
    int maxCatRow = shopCatalogMaxRow(catIds.size());
    int maxBagRow = shopBagMaxRow(bagSlots.size());

    if (hitRect(lx, ly, kShopLeftScrollX, kShopScrollUpY, kShopScrollW, kShopScrollArrowH)) {
        if (m_shopCatalogRow > 0) --m_shopCatalogRow;
        return;
    }
    if (hitRect(lx, ly, kShopLeftScrollX, kShopScrollDownY, kShopScrollW, kShopScrollArrowH)) {
        if (m_shopCatalogRow < maxCatRow) ++m_shopCatalogRow;
        return;
    }
    if (hitRect(lx, ly, kShopRightScrollX, kShopScrollUpY, kShopScrollW, kShopScrollArrowH)) {
        if (m_shopBagRow > 0) --m_shopBagRow;
        return;
    }
    if (hitRect(lx, ly, kShopRightScrollX, kShopScrollDownY, kShopScrollW, kShopScrollArrowH)) {
        if (m_shopBagRow < maxBagRow) ++m_shopBagRow;
        return;
    }

    // Left 3-row vertical catalog list (12, 76 + r*41, 124, 41)
    for (int r = 0; r < 3; ++r) {
        if (hitRect(lx, ly, 12, 76 + r * 41, 124, 41)) {
            size_t idx = static_cast<size_t>(m_shopCatalogRow + r);
            if (idx < catIds.size()) {
                m_shopSelectIsBag = false;
                m_shopSelectedItemId = catIds[idx];
                m_shopInfoTimer = 2.0;
                m_shopFeedbackUtf8.clear();
            }
            return;
        }
    }

    // Right 3x3 sellable backpack grid (165 + c*41, 76 + r*41, 40, 40)
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            if (hitRect(lx, ly, 165 + c * 41, 76 + r * 41, 40, 40)) {
                size_t idx = static_cast<size_t>((m_shopBagRow + r) * 3 + c);
                if (idx < bagSlots.size()) {
                    m_shopSelectIsBag = true;
                    m_shopSelectedItemId = bagSlots[idx].itemId;
                    m_shopInfoTimer = 2.0;
                    m_shopFeedbackUtf8.clear();
                }
                return;
            }
        }
    }

    // Bottom Buy button (21, 208, 62, 26)
    if (hitRect(lx, ly, 21, 208, 62, 26)) {
        if (!m_shopSelectIsBag && m_shopSelectedItemId > 0) {
            m_shopBuyQty = 1;
            m_shopStage = ShopStage::BuyConfirm;
        } else {
            m_shopFeedbackUtf8 = "请先在左侧货柜选择要购买的商品";
        }
        return;
    }

    // Bottom Sell button (238, 208, 62, 26)
    if (hitRect(lx, ly, 238, 208, 62, 26)) {
        if (m_shopSelectIsBag && m_shopSelectedItemId > 0) {
            auto it = m_items.find(m_shopSelectedItemId);
            if (it != m_items.end()) {
                int sellPrice = std::max(1, static_cast<int>(std::floor(it->second.price * 0.4)));
                // Add gold BEFORE removeInventoryItem (which calls saveAllState) so petData persists gold!
                m_playerGold += sellPrice;
                if (removeInventoryItem(m_shopSelectedItemId, 1)) {
                    m_shopFeedbackUtf8 = "出售 " + it->second.nameUtf8 + " +" + std::to_string(sellPrice) + "G";
                    auto remBag = getFilteredBag(m_shopTab, m_shopSubTab);
                    m_shopBagRow = std::clamp(m_shopBagRow, 0, shopBagMaxRow(remBag.size()));
                    bool stillInBag = false;
                    for (const auto& s : remBag) {
                        if (s.itemId == m_shopSelectedItemId) {
                            stillInBag = true;
                            break;
                        }
                    }
                    if (!stillInBag) {
                        if (!remBag.empty()) {
                            m_shopSelectedItemId = remBag.front().itemId;
                        } else {
                            m_shopSelectIsBag = false;
                            m_shopSelectedItemId = catIds.empty() ? 0 : catIds.front();
                        }
                    }
                } else {
                    m_playerGold -= sellPrice;
                }
            }
        } else {
            m_shopFeedbackUtf8 = "请先在右侧背包选择要出售的物品";
        }
    }
}

void App::handleHospitalClick(int lx, int ly) {
    if (m_hospitalStage == HospitalStage::Standing) {
        if (hitRect(lx, ly, 0, 0, 36, 240)) {
            closeActiveOverlay();
            return;
        }
        if (isNursePixelHit(lx, ly)) {
            int pct = (m_petHealth * 100) / std::max(1, m_petMaxHealth);
            if (pct >= 51) {
                m_hospitalTier = 0;
                m_hospitalStage = HospitalStage::HealthyMsg;
            } else if (pct >= 31) {
                m_hospitalTier = 1;
                m_hospitalStage = HospitalStage::Diagnose;
            } else if (pct >= 21) {
                m_hospitalTier = 2;
                m_hospitalStage = HospitalStage::Diagnose;
            } else if (pct >= 11) {
                m_hospitalTier = 3;
                m_hospitalStage = HospitalStage::Diagnose;
            } else {
                m_hospitalTier = 4;
                m_hospitalStage = HospitalStage::Diagnose;
            }
        }
        return;
    }

    if (m_hospitalStage == HospitalStage::Diagnose) {
        m_hospitalStage = HospitalStage::Prescribe;
        return;
    }

    if (m_hospitalStage == HospitalStage::Prescribe) {
        if (hitRect(lx, ly, 16, 179, 270, 46)) {
            m_hospitalStage = HospitalStage::ConfirmPay;
        }
        return;
    }

    if (m_hospitalStage == HospitalStage::ConfirmPay) {
        if (hitRect(lx, ly, 85, 178, 100, 22)) {
            const int cost = getHospitalTierDef(m_hospitalTier).cost;
            if (m_playerGold >= cost) {
                m_playerGold -= cost;
                m_petHealth = m_petMaxHealth;
                m_hospitalStage = HospitalStage::HealedOk;
                if (m_hasLoadedPet && !m_opts.smokeTest) savePetAndStudyState();
            } else {
                m_hospitalStage = HospitalStage::PayFailed;
            }
        } else if (hitRect(lx, ly, 85, 203, 100, 22)) {
            closeActiveOverlay();
        }
        return;
    }

    if (m_hospitalStage == HospitalStage::HealthyMsg ||
        m_hospitalStage == HospitalStage::HealedOk ||
        m_hospitalStage == HospitalStage::PayFailed) {
        closeActiveOverlay();
    }
}

void App::handleLibraryClick(int lx, int ly) {
    if (m_libCardOpen) {
        // WordCardWnd: close ONLY via X (287, 14, 23, 23)
        if (hitRect(lx, ly, 287, 14, 23, 23)) {
            closeLibraryWordCard();
            return;
        }
        if (hitRect(lx, ly, 14, 17, 20, 20)) {
            if (m_sysDict.canSound(m_libCardWord.word)) {
                playWordSound(m_libCardWord.word);
            }
            return;
        }
        for (int t = 0; t < 7; ++t) {
            if (hitRect(lx, ly, 12 + t * 43, 211, 37, 20)) {
                bool enabled = (t == 0) ||
                               (t == 1 && !m_libCardWord.fanYiWords.empty()) ||
                               (t == 2 && !m_libCardWord.jinYiWords.empty()) ||
                               (t == 3 && !m_libCardWord.tongYinWords.empty()) ||
                               (t == 4 && !m_libCardWord.xingJinWords.empty()) ||
                               (t == 5 && m_libCardWord.hasExample) ||
                               (t == 6 && m_libCardWord.hasPic);
                if (enabled) {
                    m_libCardTab = t;
                }
                return;
            }
        }
        return;
    }

    // Soft keyboard overlay (toggled by Search/Pencil button)
    if (m_libSoftKeyOpen && ly >= 148) {
        static const char* kRows[3] = {"ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ"};
        for (int r = 0; r < 3; ++r) {
            const char* row = kRows[r];
            for (int c = 0; row[c] != '\0'; ++c) {
                int bx = 10 + c * 30;
                int by = 152 + r * 22;
                if (hitRect(lx, ly, bx, by, 28, 20)) {
                    if (m_libSearchText.size() < 20) {
                        m_libSearchText.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(row[c]))));
                        applyLibrarySearch();
                    }
                    return;
                }
            }
        }
        // Bottom row: Space (190,196,36,20), Back (228,196,28,20), Clr (258,196,26,20), Hide (286,196,26,20)
        if (hitRect(lx, ly, 190, 196, 36, 20)) {
            if (m_libSearchText.size() < 20) {
                m_libSearchText.push_back(' ');
                applyLibrarySearch();
            }
            return;
        }
        if (hitRect(lx, ly, 228, 196, 28, 20)) {
            if (!m_libSearchText.empty()) {
                m_libSearchText.pop_back();
                applyLibrarySearch();
            }
            return;
        }
        if (hitRect(lx, ly, 258, 196, 26, 20)) {
            m_libSearchText.clear();
            applyLibrarySearch();
            return;
        }
        if (hitRect(lx, ly, 286, 196, 26, 20)) {
            m_libSoftKeyOpen = false;
            return;
        }
        return;
    }

    // Top-right 3 buttons: Search(217,13,25,25), Help(252,13,25,25), Close(283,13,25,25)
    if (hitRect(lx, ly, 217, 13, 25, 25)) {
        m_libSoftKeyOpen = !m_libSoftKeyOpen;
        return;
    }
    if (hitRect(lx, ly, 252, 13, 25, 25)) {
        openHelpPopup("[图书馆]");
        return;
    }
    if (hitRect(lx, ly, 283, 13, 25, 25)) {
        closeActiveOverlay();
        return;
    }
    // Tapping LibLineEdit (15, 14, 200, 30) ensures text input focus
    if (hitRect(lx, ly, 15, 14, 200, 30)) {
        SDL_StartTextInput();
        return;
    }

    int total = static_cast<int>(m_dict.azIndexTable().size());
    int maxS = std::max(0, total - 8);
    if (hitRect(lx, ly, 287, 51, 20, 20)) {
        m_libScroll = std::max(0, m_libScroll - 1);
        return;
    }
    if (hitRect(lx, ly, 287, 200, 20, 21)) {
        m_libScroll = std::min(maxS, m_libScroll + 1);
        return;
    }

    for (int r = 0; r < 8; ++r) {
        int idx = m_libScroll + r;
        if (idx >= total) break;
        if (hitRect(lx, ly, 14, 52 + r * 20, 273, 20)) {
            m_libFocusIdx = idx;
            uint32_t wid = m_dict.getAZWordId(static_cast<size_t>(idx));
            openLibraryWordCard(wid);
            return;
        }
    }
}

void App::handleSelectLibClick(int lx, int ly) {
    if (hitRect(lx, ly, 262, 60, 23, 23)) {
        m_selectLibOpen = false;
        return;
    }
    int n = static_cast<int>(m_libCandidates.size());
    int maxS = std::max(0, n - 5);
    if (hitRect(lx, ly, 272, 93, 18, 18)) {
        m_selectLibScroll = std::max(0, m_selectLibScroll - 1);
        return;
    }
    if (hitRect(lx, ly, 272, 165, 18, 18)) {
        m_selectLibScroll = std::min(maxS, m_selectLibScroll + 1);
        return;
    }
    for (int r = 0; r < 5; ++r) {
        int idx = m_selectLibScroll + r;
        if (idx >= n) break;
        if (hitRect(lx, ly, 30, 92 + r * 18, 240, 18)) {
            m_selectLibIdx = idx;
            switchActiveTextbook(m_libCandidates[static_cast<size_t>(idx)].relPath);
            m_selectLibOpen = false;
            return;
        }
    }
}

void App::handleSystemSetClick(int lx, int ly, bool& running) {
    m_sysSetNoDemoClosePressed = false;
    if (m_sysSetNoDemoMsgOpen) {
        if (hitRect(lx, ly, 229, 79, 20, 20)) {
            m_sysSetNoDemoMsgOpen = false;
        }
        return;
    }
    if (hitRect(lx, ly, 287, 7, 18, 18)) {
        m_sysSetOpen = false;
        if (!m_opts.smokeTest) SaveManager::saveSysEnv(saveDir(), !m_muted, m_volume);
        return;
    }
    if (hitRect(lx, ly, 108, 76, 18, 18) || hitRect(lx, ly, 175, 72, 20, 25)) {
        m_muted = false;
        applyAudioVolume();
        return;
    }
    if (hitRect(lx, ly, 141, 76, 18, 18) || hitRect(lx, ly, 195, 72, 20, 25)) {
        m_muted = true;
        applyAudioVolume();
        return;
    }
    if (hitRect(lx, ly, 20, 203, 85, 24)) {
        if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
        if (!m_opts.smokeTest) SaveManager::saveSysEnv(saveDir(), !m_muted, m_volume);
        m_sysSetOpen = false;
        running = false;
        return;
    }
    if (hitRect(lx, ly, 118, 203, 85, 24)) {
        if (startVideo("demo.avi", "功能演示", m_scene)) {
            m_sysSetOpen = false;
        } else {
            m_sysSetNoDemoMsgOpen = true;
        }
        return;
    }
    if (hitRect(lx, ly, 216, 203, 85, 24)) {
        if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
        if (!m_opts.smokeTest) SaveManager::saveSysEnv(saveDir(), !m_muted, m_volume);
    }
}

void App::handleMouseUp(int lx, int ly, bool& running) {
    m_mouseLogicalX = lx;
    m_mouseLogicalY = ly;
    if (m_helpPopup.handleMouseUp(lx, ly)) return;
    if (m_sysSetOpen) {
        handleSystemSetClick(lx, ly, running);
        return;
    }
    if (m_selectLibOpen) {
        if (m_selectLibScrollDragging) {
            m_selectLibScrollDragging = false;
            return;
        }
        handleSelectLibClick(lx, ly);
        return;
    }
    if (m_libScrollDragging) {
        m_libScrollDragging = false;
        return;
    }
    if (m_shopScrollDragSide >= 0) {
        if ((m_scene == SceneKind::HomeRoom || m_scene == SceneKind::MapView) &&
            m_hudOverlay == HudOverlay::ShopPreview && m_shopStage == ShopStage::Catalog) {
            if (m_shopScrollDragSide == 0) {
                int maxRow = shopCatalogMaxRow(getShopCatalogIds(m_shopTab, m_shopSubTab).size());
                m_shopCatalogRow = shopRowForThumbY(ly - m_shopScrollDragGrabY, maxRow);
            } else {
                int maxRow = shopBagMaxRow(getFilteredBag(m_shopTab, m_shopSubTab).size());
                m_shopBagRow = shopRowForThumbY(ly - m_shopScrollDragGrabY, maxRow);
            }
        }
        m_shopScrollDragSide = -1;
        return;
    }

    if (m_scene == SceneKind::VideoPlayer) {
        finishVideo();
        return;
    }

    if (m_scene == SceneKind::StartMenu) {
        int pressed = m_pressedBtn;
        m_pressedBtn = -1;
        if (pressed >= 0 && pressed < static_cast<int>(m_startButtons.size())) {
            const auto& b = m_startButtons[static_cast<size_t>(pressed)];
            if (hitRect(lx, ly, b.x, b.y, b.w, b.h)) {
                activateStartButton(static_cast<size_t>(pressed), running);
            }
        }
        return;
    }

    if (m_scene == SceneKind::HelpViewer) {
        if (lx >= 280 && lx <= 315 && ly >= 2 && ly <= 32) {
            m_scene = SceneKind::StartMenu;
            updateWindowTitle();
            return;
        }
        if (m_helpName != "icons/sysset_back.jpg") {
            if (lx >= 27 && lx <= 112 && ly >= 81 && ly <= 105) { enterHelpScreen("icons/main_hlp.jpg"); return; }
            if (lx >= 27 && lx <= 112 && ly >= 132 && ly <= 156) { enterHelpScreen("icons/main_playmethod.jpg"); return; }
            if (lx >= 27 && lx <= 112 && ly >= 182 && ly <= 206) { enterHelpScreen("icons/main_developer.jpg"); return; }
        } else {
            m_scene = SceneKind::StartMenu;
            updateWindowTitle();
        }
        return;
    }

    if (m_scene == SceneKind::NwfViewer) {
        if (!m_nwfPlayer.nextPage()) finishNwf();
        return;
    }

    if (m_scene == SceneKind::CreateTip) {
        m_createTipPressedBtn = -1;
        if (m_createTipDraggingScroll) {
            m_createTipDraggingScroll = false;
            return;
        }
        int maxScroll = std::max(0, static_cast<int>(m_createTipLines.size()) * kCreateTipLineH - kCreateTipBoxH);
        if (hitRect(lx, ly, 19, 201, 87, 26)) {
            m_scene = SceneKind::StartMenu;
            playBgm(kStartMenuBgm);
            updateWindowTitle();
        } else if (hitRect(lx, ly, 116, 201, 87, 26)) {
            m_createSelfPetId = 1;
            m_createSelfPressedBtn = -1;
            m_scene = SceneKind::CreateSelf;
            updateWindowTitle();
        } else if (hitRect(lx, ly, 214, 201, 87, 26)) {
            m_recIndices = {0, 0, 0, 0};
            m_recOpenCombo = -1;
            m_recPressedBtn = -1;
            m_scene = SceneKind::CreateRecommend;
            updateWindowTitle();
        } else if (hitRect(lx, ly, kCreateTipScrollX, 60, 16, 16)) {
            m_createTipAutoScroll = false;
            m_createTipScrollPx = std::max(0.0, m_createTipScrollPx - kCreateTipLineH);
        } else if (hitRect(lx, ly, kCreateTipScrollX, 168, 16, 16)) {
            m_createTipAutoScroll = false;
            m_createTipScrollPx = std::min(static_cast<double>(maxScroll), m_createTipScrollPx + kCreateTipLineH);
        } else if (hitRect(lx, ly, kCreateTipBoxX, kCreateTipBoxY, kCreateTipBoxW, kCreateTipBoxH)) {
            m_createTipAutoScroll = !m_createTipAutoScroll;
        }
        return;
    }

    if (m_scene == SceneKind::CreateSelf) {
        m_createSelfPressedBtn = -1;
        if (hitRect(lx, ly, 6, 85, 20, 42)) {
            if (m_createSelfPetId > 1) --m_createSelfPetId;
        } else if (hitRect(lx, ly, 294, 85, 20, 42)) {
            if (m_createSelfPetId < 3) ++m_createSelfPetId;
        } else if (hitRect(lx, ly, 50, 203, 62, 26)) {
            openCreateTip();
        } else if (hitRect(lx, ly, 206, 203, 62, 26)) {
            createNewPetAndSave(m_createSelfPetId);
        }
        return;
    }

    if (m_scene == SceneKind::CreateRecommend) {
        m_recPressedBtn = -1;
        if (m_recOpenCombo >= 0 && m_recOpenCombo < 4) {
            const auto& g = kRecommendGroups[static_cast<size_t>(m_recOpenCombo)];
            for (int opt = 0; opt < g.count; ++opt) {
                if (hitRect(lx, ly, g.x, g.y + 22 + opt * 18, 100, 18)) {
                    m_recIndices[static_cast<size_t>(m_recOpenCombo)] = opt;
                    m_recOpenCombo = -1;
                    return;
                }
            }
        }
        for (int i = 0; i < 4; ++i) {
            const auto& g = kRecommendGroups[static_cast<size_t>(i)];
            if (hitRect(lx, ly, g.x, g.y, 100, 22)) {
                m_recOpenCombo = (m_recOpenCombo == i) ? -1 : i;
                return;
            }
        }
        m_recOpenCombo = -1;
        if (hitRect(lx, ly, 50, 202, 65, 26)) {
            openCreateTip();
        } else if (hitRect(lx, ly, 206, 202, 65, 26)) {
            int sum = 0;
            for (size_t i = 0; i < 4; ++i) {
                sum += kRecommendGroups[i].values[static_cast<size_t>(m_recIndices[i])];
            }
            int petId = (sum < 11) ? 1 : (sum < 19 ? 2 : 3);
            createNewPetAndSave(petId);
        }
        return;
    }

    if (m_scene == SceneKind::PropertyList) {
        m_propPressedBtn = -1;
        if (m_recreateConfirmOpen) {
            if (hitRect(lx, ly, 91, 153, 62, 26)) {
                SaveManager::deleteAllSaveFiles(saveDir());
                m_hasLoadedPet = false;
                m_recreateConfirmOpen = false;
                openCreateTip();
            } else if (hitRect(lx, ly, 164, 153, 62, 26)) {
                m_recreateConfirmOpen = false;
            }
            return;
        }
        if (hitRect(lx, ly, 279, 24, 22, 22)) {
            if (m_nicknameEditing) {
                if (!m_nicknameEditBuf.empty()) {
                    m_petNameUtf8 = m_nicknameEditBuf;
                    if (m_hasLoadedPet && !m_opts.smokeTest) savePetAndStudyState();
                }
                m_nicknameEditing = false;
                SDL_StopTextInput();
            } else {
                m_nicknameEditBuf = m_petNameUtf8;
                m_nicknameEditing = true;
                SDL_StartTextInput();
            }
            return;
        }
        if (m_nicknameEditing) {
            if (!m_nicknameEditBuf.empty()) {
                m_petNameUtf8 = m_nicknameEditBuf;
                if (m_hasLoadedPet && !m_opts.smokeTest) savePetAndStudyState();
            }
            m_nicknameEditing = false;
            SDL_StopTextInput();
        }
        if (hitRect(lx, ly, 18, 201, 87, 26)) {
            if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
            m_scene = SceneKind::StartMenu;
            playBgm(kStartMenuBgm);
            updateWindowTitle();
        } else if (hitRect(lx, ly, 116, 201, 87, 26)) {
            m_recreateConfirmOpen = true;
        } else if (hitRect(lx, ly, 214, 201, 87, 26)) {
            enterHome(1, 55, 230);
        }
        return;
    }

    if (m_scene != SceneKind::HomeRoom && m_scene != SceneKind::MapView) return;

    if (m_upgradeModal != UpgradeModal::None) {
        m_upgradeTipQuitPressed = false;
        if (m_upgradeModal == UpgradeModal::Congratulation) {
            if (m_upgradeCanClose) {
                m_upgradeModal = UpgradeModal::None;
            }
        } else if (hitRect(lx, ly, 242, 58, 21, 21)) {
            m_upgradeModal = UpgradeModal::None;
        }
        return;
    }

    // 1. Active HUD overlay consumes all clicks
    if (m_hudOverlay != HudOverlay::None) {
        if (m_hudOverlay == HudOverlay::MiniGame) {
            m_miniGames.handleMouseUp(lx, ly);
            return;
        }
        if (m_hudOverlay == HudOverlay::HomeDialog) {
            if (hitRect(lx, ly, 10, 157, 35, 20)) {
                int dtype = m_homeDialogType;
                closeActiveOverlay();
                m_homeDialogTimer = 0.0;
                m_homeDialogInterval = 180.0;
                if (dtype != 0) {
                    enterMap(2, 24, 19);
                }
            } else if (m_homeDialogType != 0 && hitRect(lx, ly, 10, 180, 35, 20)) {
                closeActiveOverlay();
                m_homeDialogTimer = 0.0;
                m_homeDialogInterval = 180.0;
            }
            return;
        }
        if (m_hudOverlay == HudOverlay::QuickStatusTip) {
            closeActiveOverlay();
            return;
        }
        if (m_hudOverlay == HudOverlay::NpcDialog) {
            advanceNpcDialog();
            return;
        }
        if (m_hudOverlay == HudOverlay::BattlePreview) {
            handleEncounterClick(lx, ly);
            return;
        }
        if (m_hudOverlay == HudOverlay::LibraryPreview) {
            m_libPressedBtn = -1;
            handleLibraryClick(lx, ly);
            return;
        }
        if (m_hudOverlay == HudOverlay::HospitalPreview) {
            handleHospitalClick(lx, ly);
            return;
        }
        if (m_hudOverlay == HudOverlay::ShopPreview) {
            handleShopClick(lx, ly);
            return;
        }
        if (m_hudOverlay == HudOverlay::BattlePreview) {
            if (m_encTipOpen) {
                m_encTipClosePressed = hitRect(lx, ly, 229, 79, 20, 20);
            }
            return;
        }
        if (m_hudOverlay == HudOverlay::PetStatus) {
            m_statusShapePressedBtn = -1;
            m_statusPressedBtn = -1;
            if (m_statusShapeOpen) {
                if (hitRect(lx, ly, 230, 61, 20, 20)) {
                    m_statusShapeOpen = false;
                } else if (hitRect(lx, ly, 47, 104, 17, 33) && m_statusShapeIdx > 1) {
                    --m_statusShapeIdx;
                } else if (hitRect(lx, ly, 257, 104, 17, 33) && m_statusShapeIdx < petPortraitStage()) {
                    ++m_statusShapeIdx;
                }
                return;
            }
            if (hitRect(lx, ly, 285, 5, 20, 20)) closeActiveOverlay();
            else if (hitRect(lx, ly, 263, 5, 20, 20)) openHelpPopup("[宠物状态]");
            else if (hitRect(lx, ly, 255, 180, 20, 20) && m_statusPage > 1) --m_statusPage;
            else if (hitRect(lx, ly, 282, 180, 20, 20) && m_statusPage < 3) ++m_statusPage;
            else if (hitRect(lx, ly, 165, 208, 62, 26)) openBackpack(0, -1);
            else if (hitRect(lx, ly, 238, 208, 62, 26)) {
                m_statusShapeOpen = true;
                m_statusShapeIdx = petPortraitStage();
            } else if (m_statusPage == 3 && m_petPotential > 0) {
                bool changed = false;
                if (hitRect(lx, ly, 282, 50, 20, 20)) { applyPotentialAdd(0); changed = true; }
                else if (hitRect(lx, ly, 282, 82, 20, 20)) { applyPotentialAdd(1); changed = true; }
                else if (hitRect(lx, ly, 282, 113, 20, 20)) { applyPotentialAdd(2); changed = true; }
                else if (hitRect(lx, ly, 172, 148, 124, 27)) { applyPotentialAutoDistribute(); changed = true; }
                if (changed && m_hasLoadedPet && !m_opts.smokeTest) {
                    savePetAndStudyState();
                }
            }
            return;
        }
        if (m_hudOverlay == HudOverlay::Backpack) {
            handleBackpackClick(lx, ly);
            return;
        }
        if (m_hudOverlay == HudOverlay::TaskList) {
            handleTaskListClick(lx, ly);
            return;
        }
        if (m_hudOverlay == HudOverlay::Help) {
            if (hitRect(lx, ly, 287, 7, 18, 18)) closeActiveOverlay();
            return;
        }
        if (m_hudOverlay == HudOverlay::SystemSet) {
            if (hitRect(lx, ly, 287, 7, 18, 18) || hitRect(lx, ly, 216, 203, 85, 24)) {
                closeActiveOverlay();
            } else if (hitRect(lx, ly, 108, 76, 18, 18) || hitRect(lx, ly, 175, 72, 20, 25)) {
                m_muted = false;
                if (m_audioReady) {
                    if (Mix_PausedMusic()) Mix_ResumeMusic();
                    else if (m_currentMusic) Mix_PlayMusic(m_currentMusic, -1);
                }
                updateWindowTitle();
            } else if (hitRect(lx, ly, 141, 76, 18, 18) || hitRect(lx, ly, 195, 72, 20, 25)) {
                m_muted = true;
                if (m_audioReady) Mix_PauseMusic();
                updateWindowTitle();
            } else if (hitRect(lx, ly, 20, 203, 85, 24)) {
                closeActiveOverlay();
                m_scene = SceneKind::StartMenu;
                playBgm(kStartMenuBgm);
                updateWindowTitle();
            }
            return;
        }
        return;
    }

    // 2. Bottom-right Menu button
    bool isHome = (m_scene == SceneKind::HomeRoom);
    int btnX = isHome ? kHomeMenuBtnX : kMapMenuBtnX;
    int btnY = isHome ? kHomeMenuBtnY : kMapMenuBtnY;
    bool wasMenuBtn = m_menuBtnPressed;
    m_menuBtnPressed = false;
    if (!(isHome && m_homeDecorateMode) && hitRect(lx, ly, btnX, btnY, kMenuBtnW, kMenuBtnH)) {
        if (wasMenuBtn) m_menuOpen = !m_menuOpen;
        return;
    }

    // 3. Open popup menu bar
    int popPressed = m_menuPressedIdx;
    m_menuPressedIdx = -1;
    if (m_menuOpen) {
        int barX = isHome ? kHomePopBarX : kMapPopBarX;
        int barY = isHome ? kHomePopBarY : kMapPopBarY;
        int slot = 0;
        for (size_t i = 0; i < m_popMenuButtons.size(); ++i) {
            if (!isHome && i == 2) continue;
            int bx = barX + slot * kPopItemW;
            if (hitRect(lx, ly, bx, barY, kPopItemW, kPopItemH)) {
                if (popPressed == static_cast<int>(i) || popPressed == -1) {
                    m_menuOpen = false;
                    if (i == 0) m_hudOverlay = HudOverlay::PetStatus;
                    else if (i == 1) openBackpack(0, -1);
                    else if (i == 2) {
                        m_homeDecorateMode = true;
                        m_homeDecorSelectedIdx = -1;
                        m_homeOperateMenuOpen = false;
                        m_homeMoveArrowsVisible = false;
                        m_homeWalking = false;
                        m_homeWalkWaypoints.clear();
                        m_homePendingAction = PendingHomeAction{};
                        m_homeActivity = HomeActivity::None;
                        m_homeActivityItemIdx = -1;
                    } else if (i == 3) {
                        refreshTaskList();
                        m_hudOverlay = HudOverlay::TaskList;
                    } else if (i == 4) {
                        if (isHome) openHelpPopup("[我的家]");
                        else openHelpPopup(m_currentMapId == 1 ? "[宠物学堂]" : "[外出郊游]");
                    } else if (i == 5) {
                        openSystemSet();
                    }
                }
                return;
            }
            ++slot;
        }
        m_menuOpen = false;
        return;
    }

    // 4. HomeRoom clicks
    if (isHome) {
        if (m_homeTipOpen) {
            m_homeTipOpen = false;
            return;
        }
        if (isHomeFirstIn()) {
            m_taskDb.setKeyValue("task0_hint0", "宠物之家帮助");
            m_taskDb.setKeyValue("task0_hint0_nwf", "宠物之家帮助.nwf");
            m_taskDb.setKeyValue("task0", "新手帮助");
            if (!m_opts.smokeTest) m_taskDb.save(saveDir());
            startNwf("宠物之家帮助.nwf", SceneKind::HomeRoom);
            return;
        }
        if (m_homeDecorateMode) {
            if (hitRect(lx, ly, 255, 210, 65, 30)) {
                m_homeDecorateMode = false;
                m_homeDecorSelectedIdx = -1;
                m_homeOperateMenuOpen = false;
                m_homeMoveArrowsVisible = false;
                if (m_hasLoadedPet && !m_opts.smokeTest) saveAllState();
                return;
            }
            if (m_homeOperateMenuOpen) {
                bool canMove = (m_homeDecorSelectedIdx >= 0 &&
                                m_homeDecorSelectedIdx < static_cast<int>(m_homeItems.size()) &&
                                m_homeItems[static_cast<size_t>(m_homeDecorSelectedIdx)].moved != 0);
                if (hitRect(lx, ly, m_homeOperateMenuX, m_homeOperateMenuY, 39, 54)) {
                    int row = (ly - m_homeOperateMenuY) / 18;
                    if (row == 0 && canMove) {
                        m_homeOperateMenuOpen = false;
                        updateHomeDecorArrows();
                    } else if (row == 1 && !canMove) {
                        m_homeOperateMenuOpen = false;
                        openBackpack(1, m_homeDecorSelectedIdx);
                    } else if (row == 2 && canMove) {
                        m_homeOperateMenuOpen = false;
                        homeDeleteDecoration(m_homeDecorSelectedIdx);
                    }
                    return;
                }
                m_homeOperateMenuOpen = false;
            }
            if (m_homeMoveArrowsVisible) {
                if (m_homeCanMoveLeft &&
                    hitRect(lx, ly, m_homeLeftArrowRect.x, m_homeLeftArrowRect.y,
                            m_homeLeftArrowRect.w, m_homeLeftArrowRect.h)) {
                    homeMoveSelected(-1);
                    return;
                }
                if (m_homeCanMoveRight &&
                    hitRect(lx, ly, m_homeRightArrowRect.x, m_homeRightArrowRect.y,
                            m_homeRightArrowRect.w, m_homeRightArrowRect.h)) {
                    homeMoveSelected(+1);
                    return;
                }
            }
            int picked = pickHomeDecorationAt(lx, ly);
            if (picked >= 0) {
                m_homeDecorSelectedIdx = picked;
                m_homeMoveArrowsVisible = false;
                m_homeOperateMenuX = std::clamp(lx, 0, kLogicalW - 39);
                m_homeOperateMenuY = std::clamp(ly, 0, kLogicalH - 54);
                m_homeOperateMenuOpen = true;
            }
            return;
        }
        int petLeft = static_cast<int>(std::lround(m_homePetX)) - m_petFrameW / 2;
        int petTop = static_cast<int>(std::lround(m_homePetY)) - m_petFrameH;
        if (m_homeActivity != HomeActivity::None && m_homeActivityItemIdx >= 0 &&
            static_cast<size_t>(m_homeActivityItemIdx) < m_homeItems.size()) {
            const auto& hi = m_homeItems[static_cast<size_t>(m_homeActivityItemIdx)];
            if (hi.room == m_homeRoomIdx) {
                int fw = 80, fh = 128;
                getRessPicTexture("decorate.bin", static_cast<uint32_t>(hi.pictureId), &fw, &fh);
                petLeft = hi.roomX + (fw - m_petFrameW) / 2;
                petTop = 160 - (m_petFrameH * 2) / 3;
            }
        }
        if (hitRect(lx, ly, petLeft, petTop, m_petFrameW, m_petFrameH)) {
            m_statusTipAnchorX = std::clamp(lx, 0, kLogicalW);
            m_statusTipAnchorY = std::clamp(ly, 0, kLogicalH);
            m_hudOverlay = HudOverlay::QuickStatusTip;
            return;
        }

        auto clearHomeActivity = [&]() {
            m_homeActivity = HomeActivity::None;
            m_homeActivityItemIdx = -1;
            m_homeActivityTimer = 0.0;
        };

        // Parlor exit button -> walk to (24, 218) and go out to Map 2 (24, 19)
        if (m_homeRoomIdx == 1 && hitRect(lx, ly, 2, 202, 58, 36)) {
            clearHomeActivity();
            PendingHomeAction act;
            act.kind = PendingHomeAction::Kind::GoOutToWorld;
            startHomeWalkTo(24, 218, act);
            return;
        }

        // Room doors in Homes.ini (id == 17039365)
        for (const auto& hi : m_homeItems) {
            if (hi.room != m_homeRoomIdx || hi.id != 17039365) continue;
            int dw = 40, dh = 80;
            getRessPicTexture("decorate.bin", static_cast<uint32_t>(hi.pictureId), &dw, &dh);
            if (hitRect(lx, ly, hi.roomX, hi.roomY, dw, dh)) {
                clearHomeActivity();
                PendingHomeAction act;
                act.kind = PendingHomeAction::Kind::SwitchRoom;
                int walkX = std::clamp(hi.roomX + dw / 2, 22, 298);
                if (m_homeRoomIdx == 0) {
                    act.targetRoom = 1; act.targetX = 46; act.targetY = 195;
                } else if (m_homeRoomIdx == 1 && hi.roomX < 160) {
                    act.targetRoom = 0; act.targetX = 274; act.targetY = 195;
                } else if (m_homeRoomIdx == 1) {
                    act.targetRoom = 2; act.targetX = 46; act.targetY = 195;
                } else {
                    act.targetRoom = 1; act.targetX = 274; act.targetY = 195;
                }
                startHomeWalkTo(walkX, kHomeFloorTopY + 8, act);
                return;
            }
        }

        // Interactive furniture: Bed (Bedroom sleep) & Bathtub / Shower (Bathroom bath)
        for (size_t i = 0; i < m_homeItems.size(); ++i) {
            const auto& hi = m_homeItems[i];
            if (hi.room != m_homeRoomIdx) continue;
            bool isBed = ((hi.id & 0xff0000) == 0x20000) || (hi.position == 6);
            bool isTub = ((hi.id & 0xff0000) == 0x30000) || (hi.position == 7);
            if (!isBed && !isTub && !(m_homeRoomIdx == 0 && hi.id == 17170474)) continue;

            int fw = 80, fh = isBed ? 160 : (isTub ? 128 : 40);
            getRessPicTexture("decorate.bin", static_cast<uint32_t>(hi.pictureId), &fw, &fh);
            if (!hitRect(lx, ly, hi.roomX, hi.roomY, fw, fh)) continue;

            if (isBed) {
                clearHomeActivity();
                PendingHomeAction act;
                act.kind = PendingHomeAction::Kind::EnterSleep;
                act.itemIdx = static_cast<int>(i);
                int walkX = std::clamp(hi.roomX - m_petFrameW / 2, 22, 298);
                startHomeWalkTo(walkX, kHomeFloorTopY + 8, act);
                return;
            }

            size_t tubIdx = i;
            int tubX = hi.roomX;
            int tubW = fw;
            if (!isTub) {
                bool foundTub = false;
                for (size_t j = 0; j < m_homeItems.size(); ++j) {
                    const auto& t = m_homeItems[j];
                    if (t.room == 0 && (((t.id & 0xff0000) == 0x30000) || t.position == 7)) {
                        tubIdx = j;
                        tubX = t.roomX;
                        int th = 128;
                        getRessPicTexture("decorate.bin", static_cast<uint32_t>(t.pictureId), &tubW, &th);
                        foundTub = true;
                        break;
                    }
                }
                if (!foundTub) continue;
            }
            clearHomeActivity();
            PendingHomeAction act;
            act.kind = PendingHomeAction::Kind::EnterBath;
            act.itemIdx = static_cast<int>(tubIdx);
            int walkX = std::clamp(tubX + tubW + m_petFrameW / 2, 22, 298);
            startHomeWalkTo(walkX, kHomeFloorTopY + 8, act);
            return;
        }

        // Walk smoothly to clicked floor position
        if (ly >= 150) {
            clearHomeActivity();
            startHomeWalkTo(lx, ly, PendingHomeAction{});
        }
        return;
    }

    // 5. MapView clicks -> MailHint first-entry NWF / pet sprite / NPC / monster / building / portal / BFS walkable tile
    if (isMapFirstIn()) {
        if (m_currentMapId == 2) {
            m_taskDb.setKeyValue("task0", "新手帮助");
            m_taskDb.setKeyValue("task0_hint1", "新手村帮助");
            m_taskDb.setKeyValue("task0_hint1_nwf", "新手村.nwf");
            if (!m_opts.smokeTest) m_taskDb.save(saveDir());
            startNwf("新手村.nwf", SceneKind::MapView);
        } else if (m_currentMapId == 4) {
            m_taskDb.setKeyValue("task0", "新手帮助");
            m_taskDb.setKeyValue("task0_hint2", "战斗地图帮助");
            m_taskDb.setKeyValue("task0_hint2_nwf", "战斗地图帮助.nwf");
            if (!m_opts.smokeTest) m_taskDb.save(saveDir());
            startNwf("战斗地图帮助.nwf", SceneKind::MapView);
        }
        return;
    }
    int camX = 0, camY = 0;
    getCameraOrigin(camX, camY);

    int petDrawX = static_cast<int>(std::lround(m_petPxX)) + m_map.gridWidth / 2 - m_petFrameW / 2 - camX;
    int petDrawY = static_cast<int>(std::lround(m_petPxY)) + m_map.gridHeight - m_petFrameH - camY;
    if (hitRect(lx, ly, petDrawX, petDrawY, m_petFrameW, m_petFrameH)) {
        m_statusTipAnchorX = std::clamp(petDrawX + m_petFrameW / 2, 0, kLogicalW);
        m_statusTipAnchorY = std::clamp(petDrawY + m_petFrameH / 2, 0, kLogicalH);
        m_hudOverlay = HudOverlay::QuickStatusTip;
        return;
    }

    int worldX = camX + lx;
    int worldY = camY + ly;
    int tx = worldX / std::max(1, m_map.gridWidth);
    int ty = worldY / std::max(1, m_map.gridHeight);

    // NPC sprite click (only clickable ItemType 5 with Enable=1; ItemType 7 decorations pass through)
    for (const auto& npc : m_mapNpcs) {
        if (npc.itemType != 5 || npc.enable != 1) continue;
        int nx = npc.posX * m_map.gridWidth;
        int ny = npc.posY * m_map.gridHeight;
        int nw = std::max(m_map.gridWidth, npc.frameW);
        int nh = std::max(m_map.gridHeight, npc.frameH);
        if (hitRect(worldX, worldY, nx, ny, nw, nh)) {
            int gx = 0, gy = 0;
            if (findNearestWalkable(npc.walkToX, npc.walkToY, gx, gy)) {
                PendingMapAction act;
                act.kind = PendingMapAction::Kind::NpcTalk;
                act.npcId = npc.npcId;
                act.headPng = npc.headPng;
                startWalkTo(gx, gy, act);
            }
            return;
        }
    }

    // Visible fixed monster click (ItemType 1 with Carton sprites; invisible random zones pass through)
    for (size_t i = 0; i < m_mapMonsters.size(); ++i) {
        const auto& mon = m_mapMonsters[i];
        if (mon.enable == 0 || !mon.visible || mon.frames.empty()) continue;
        int mx = mon.tileX * m_map.gridWidth;
        int my = mon.tileY * m_map.gridHeight;
        int mw = std::max(m_map.gridWidth, mon.frameW);
        int mh = std::max(m_map.gridHeight, mon.frameH);
        if (hitRect(worldX, worldY, mx, my, mw, mh)) {
            int gx = 0, gy = 0;
            if (findNearestWalkable(mon.tileX, mon.tileY, gx, gy)) {
                PendingMapAction act;
                act.kind = PendingMapAction::Kind::MonsterBattle;
                act.monsterIdx = static_cast<int>(i);
                startWalkTo(gx, gy, act);
            }
            return;
        }
    }

    // Visible MapTRIGGEREVENT (ItemType 6) click -> walk to clicked tile
    for (const auto& ev : m_mapEvents) {
        if (ev.itemType != 6 || ev.enable == 0 || ev.visible == 0) continue;
        int ex = ev.posX * m_map.gridWidth;
        int ey = ev.posY * m_map.gridHeight;
        int ew = std::max(m_map.gridWidth, ev.w);
        int eh = std::max(m_map.gridHeight, ev.h);
        if (hitRect(worldX, worldY, ex, ey, ew, eh) && isWalkableTile(tx, ty)) {
            startWalkTo(tx, ty, PendingMapAction{});
            return;
        }
    }

    // Exact Area0..AreaH bitmask check on portals & buildings
    for (const auto& item : m_map.items) {
        if (item.enable != 1) continue;
        if (item.itemType == 3 && item.targetMapId > 0 && item.containsTile(tx, ty)) {
            int gx = 0, gy = 0;
            if (findNearestWalkable(item.walkToX, item.walkToY, gx, gy)) {
                PendingMapAction act;
                act.kind = PendingMapAction::Kind::Portal;
                act.targetMapId = item.targetMapId;
                act.destX = item.destX;
                act.destY = item.destY;
                startWalkTo(gx, gy, act);
            }
            return;
        }
        if (item.itemType == 2 && item.functionId > 0 && item.containsTile(tx, ty)) {
            int gx = 0, gy = 0;
            if (findNearestWalkable(item.walkToX, item.walkToY, gx, gy)) {
                PendingMapAction act;
                act.kind = PendingMapAction::Kind::BuildingNotice;
                act.functionId = item.functionId;
                startWalkTo(gx, gy, act);
            }
            return;
        }
    }

    // Ground click -> BFS smooth walk
    if (isWalkableTile(tx, ty)) {
        startWalkTo(tx, ty, PendingMapAction{});
    }
}

void App::handleEvent(const SDL_Event& ev, bool& running) {
    switch (ev.type) {
        case SDL_QUIT:
            running = false;
            break;
        case SDL_KEYDOWN:
            if (ev.key.repeat != 0 && m_hudOverlay == HudOverlay::MiniGame &&
                m_miniGames.stage() == MiniGameStage::Playing) {
                break;
            }
            handleKeyAction(m_keymap.mapKeycode(ev.key.keysym.sym), ev.key.keysym.sym, running);
            break;
        case SDL_TEXTINPUT:
            if (m_scene == SceneKind::PropertyList && m_nicknameEditing) {
                std::string chunk(ev.text.text);
                if (!chunk.empty() && chunk != "\r" && chunk != "\n") {
                    if (utf8CodepointCount(m_nicknameEditBuf) + utf8CodepointCount(chunk) <= 5) {
                        m_nicknameEditBuf += chunk;
                    }
                }
            } else if ((m_scene == SceneKind::HomeRoom || m_scene == SceneKind::MapView) &&
                       m_hudOverlay == HudOverlay::LibraryPreview && !m_libCardOpen &&
                       !m_helpPopup.isOpen() && !m_selectLibOpen && !m_sysSetOpen) {
                std::string chunk(ev.text.text);
                for (unsigned char ch : chunk) {
                    if (ch >= 0x20 && ch < 0x7F && m_libSearchText.size() < 20) {
                        m_libSearchText.push_back(static_cast<char>(ch));
                    }
                }
                applyLibrarySearch();
            }
            break;
        case SDL_MOUSEMOTION:
            handleMouseMove(ev.motion.x, ev.motion.y);
            break;
        case SDL_MOUSEBUTTONDOWN:
            if (ev.button.button == SDL_BUTTON_LEFT) handleMouseDown(ev.button.x, ev.button.y);
            break;
        case SDL_MOUSEBUTTONUP:
            if (ev.button.button == SDL_BUTTON_LEFT) {
                handleMouseUp(ev.button.x, ev.button.y, running);
            } else if (ev.button.button == SDL_BUTTON_RIGHT) {
                if (m_scene == SceneKind::NwfViewer) {
                    finishNwf();
                } else if (m_scene == SceneKind::HomeRoom || m_scene == SceneKind::MapView) {
                    if (m_hudOverlay != HudOverlay::None) closeActiveOverlay();
                    else if (m_menuOpen) m_menuOpen = false;
                }
            }
            break;
        case SDL_MOUSEWHEEL:
            if (m_helpPopup.isOpen()) {
                int wy = ev.wheel.y;
                if (ev.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) wy = -wy;
                m_helpPopup.handleMouseWheel(wy);
            } else if (m_selectLibOpen) {
                int wy = ev.wheel.y;
                if (ev.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) wy = -wy;
                if (wy != 0) {
                    int maxS = std::max(0, static_cast<int>(m_libCandidates.size()) - 5);
                    m_selectLibScroll = std::clamp(m_selectLibScroll + ((wy > 0) ? -1 : 1), 0, maxS);
                }
            } else if (m_scene == SceneKind::CreateTip) {
                int wy = ev.wheel.y;
                if (ev.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) wy = -wy;
                if (wy != 0) {
                    m_createTipAutoScroll = false;
                    int maxScroll = std::max(0, static_cast<int>(m_createTipLines.size()) * kCreateTipLineH - kCreateTipBoxH);
                    m_createTipScrollPx = std::clamp(m_createTipScrollPx - wy * kCreateTipLineH,
                                                     0.0, static_cast<double>(maxScroll));
                }
            } else if (m_scene == SceneKind::HomeRoom || m_scene == SceneKind::MapView) {
                int wy = ev.wheel.y;
                if (ev.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) wy = -wy;
                if (wy != 0) {
                    if (m_hudOverlay == HudOverlay::MiniGame) {
                        m_miniGames.handleMouseWheel(wy, m_mouseLogicalX);
                    } else if (m_hudOverlay == HudOverlay::LibraryPreview && !m_libCardOpen) {
                        int maxS = std::max(0, static_cast<int>(m_dict.azIndexTable().size()) - 8);
                        m_libScroll = std::clamp(m_libScroll + ((wy > 0) ? -1 : 1), 0, maxS);
                    } else if (m_hudOverlay == HudOverlay::ShopPreview && m_shopStage == ShopStage::Catalog) {
                        int delta = (wy > 0) ? -1 : 1;
                        if (m_mouseLogicalX < 160) {
                            int maxRow = shopCatalogMaxRow(getShopCatalogIds(m_shopTab, m_shopSubTab).size());
                            m_shopCatalogRow = std::clamp(m_shopCatalogRow + delta, 0, maxRow);
                        } else {
                            int maxRow = shopBagMaxRow(getFilteredBag(m_shopTab, m_shopSubTab).size());
                            m_shopBagRow = std::clamp(m_shopBagRow + delta, 0, maxRow);
                        }
                    }
                }
            }
            break;
        default:
            break;
    }
}

void App::updateHomeWalking(double dt) {
    if (m_hudOverlay == HudOverlay::None && !m_menuOpen) {
        const Uint8* ks = SDL_GetKeyboardState(nullptr);
        double vx = 0.0, vy = 0.0;
        if (ks[SDL_SCANCODE_LEFT] || ks[SDL_SCANCODE_A]) vx -= 1.0;
        if (ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D]) vx += 1.0;
        if (ks[SDL_SCANCODE_UP] || ks[SDL_SCANCODE_W]) vy -= 1.0;
        if (ks[SDL_SCANCODE_DOWN] || ks[SDL_SCANCODE_S]) vy += 1.0;

        if (vx != 0.0 || vy != 0.0) {
            m_homeWalking = false;
            m_homeWalkWaypoints.clear();
            m_homePendingAction = PendingHomeAction{};
            m_homeActivity = HomeActivity::None;
            m_homeActivityItemIdx = -1;
            m_homeActivityTimer = 0.0;
            double len = std::hypot(vx, vy);
            double dx = (vx / len) * kWalkSpeedPxPerSec * dt;
            double dy = (vy / len) * kWalkSpeedPxPerSec * dt;
            m_homePetX = std::clamp(m_homePetX + dx, 18.0, 302.0);
            m_homePetY = std::clamp(m_homePetY + dy, static_cast<double>(kHomeFloorTopY), static_cast<double>(kHomeFloorBotY));
            if (std::abs(vx) >= std::abs(vy)) m_petDir = (vx < 0.0) ? 2 : 3;
            else m_petDir = (vy < 0.0) ? 1 : 0;

            m_homeWalkAccum += std::hypot(dx, dy);
            while (m_homeWalkAccum >= 5.0) {
                m_homeWalkAccum -= 5.0;
                m_petFrame = (m_petFrame + 1) % 4;
            }
            return;
        }
    }

    if (!m_homeWalking) {
        m_petFrame = 0;
        if (m_homeActivity != HomeActivity::None) {
            m_homeActivityTimer += dt;
            while (m_homeActivityTimer >= 1.0) {
                m_homeActivityTimer -= 1.0;
                if (m_homeActivity == HomeActivity::Sleeping) {
                    int gain = 10;
                    if (m_homeActivityItemIdx >= 0 &&
                        static_cast<size_t>(m_homeActivityItemIdx) < m_homeItems.size()) {
                        int b = m_homeItems[static_cast<size_t>(m_homeActivityItemIdx)].bloodPerSec;
                        if (b > 0) gain = b;
                    }
                    m_petEnergy = std::min(m_petMaxEnergy, m_petEnergy + gain);
                } else if (m_homeActivity == HomeActivity::Bathing) {
                    int gain = 5;
                    if (m_homeActivityItemIdx >= 0 &&
                        static_cast<size_t>(m_homeActivityItemIdx) < m_homeItems.size()) {
                        int c = m_homeItems[static_cast<size_t>(m_homeActivityItemIdx)].cleanness;
                        if (c > 0) gain = c;
                    }
                    m_petCleanness = std::min(m_petMaxCleanness, m_petCleanness + gain);
                }
            }
        }
        return;
    }

    if (m_homeWalkWaypoints.empty()) {
        m_homeWalking = false;
        m_petFrame = 0;
        m_homeWalkAccum = 0.0;
        if (m_homePendingAction.kind != PendingHomeAction::Kind::None) {
            executePendingHomeAction();
        }
        return;
    }

    constexpr double kHomeStepPx = 6.0;
    const double stepInterval = kHomeStepPx / kWalkSpeedPxPerSec;
    m_homeWalkAccum += dt;
    while (m_homeWalking && !m_homeWalkWaypoints.empty() && m_homeWalkAccum + 1e-9 >= stepInterval) {
        m_homeWalkAccum = std::max(0.0, m_homeWalkAccum - stepInterval);
        auto next = m_homeWalkWaypoints.front();
        m_homeWalkWaypoints.pop_front();
        double dx = static_cast<double>(next.first) - m_homePetX;
        double dy = static_cast<double>(next.second) - m_homePetY;
        if (std::abs(dx) >= std::abs(dy) && std::abs(dx) > 0.001) {
            m_petDir = (dx < 0.0) ? 2 : 3;
        } else if (std::abs(dy) > 0.001) {
            m_petDir = (dy < 0.0) ? 1 : 0;
        }
        m_homePetX = static_cast<double>(next.first);
        m_homePetY = static_cast<double>(next.second);
        m_petFrame = (m_petFrame + 1) % 4;
        if (m_homeWalkWaypoints.empty()) {
            m_homeWalking = false;
            m_petFrame = 0;
            m_homeWalkAccum = 0.0;
            if (m_homePendingAction.kind != PendingHomeAction::Kind::None) {
                executePendingHomeAction();
            }
            break;
        }
    }
}

void App::updateMapWalking(double dt) {
    if (!m_isWalking && m_hudOverlay == HudOverlay::None && !m_menuOpen) {
        const Uint8* ks = SDL_GetKeyboardState(nullptr);
        int dx = 0, dy = 0;
        int wantDir = m_petDir;
        if (ks[SDL_SCANCODE_UP] || ks[SDL_SCANCODE_W]) { dy = -1; wantDir = 1; }
        else if (ks[SDL_SCANCODE_DOWN] || ks[SDL_SCANCODE_S]) { dy = 1; wantDir = 0; }
        else if (ks[SDL_SCANCODE_LEFT] || ks[SDL_SCANCODE_A]) { dx = -1; wantDir = 2; }
        else if (ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D]) { dx = 1; wantDir = 3; }

        if (dx != 0 || dy != 0) {
            m_walkPath.clear();
            m_pendingAction = PendingMapAction{};
            m_petDir = wantDir;
            int nx = m_petTileX + dx;
            int ny = m_petTileY + dy;
            if (isWalkableTile(nx, ny)) {
                m_stepTargetTileX = nx;
                m_stepTargetTileY = ny;
                m_isWalking = true;
                m_walkStepAccum = 0.0;
            }
        }
    }

    if (!m_isWalking) {
        m_petFrame = 0;
        return;
    }

    // 1:1 with QScreenWindows::movePet (QScreenWindows.c:2108-2228): 5px/step orthogonal grid walk
    constexpr double kMapStepPx = 5.0;
    const double stepInterval = kMapStepPx / kWalkSpeedPxPerSec;
    m_walkStepAccum += dt;
    while (m_isWalking && m_walkStepAccum + 1e-9 >= stepInterval) {
        m_walkStepAccum = std::max(0.0, m_walkStepAccum - stepInterval);
        double targetPxX = static_cast<double>(m_stepTargetTileX * m_map.gridWidth);
        double targetPxY = static_cast<double>(m_stepTargetTileY * m_map.gridHeight);
        double remX = targetPxX - m_petPxX;
        double remY = targetPxY - m_petPxY;

        if (std::abs(remX) > 0.001) {
            double moveX = std::min(kMapStepPx, std::abs(remX));
            m_petPxX += (remX > 0.0) ? moveX : -moveX;
            m_petDir = (remX < 0.0) ? 2 : 3;
        } else if (std::abs(remY) > 0.001) {
            double moveY = std::min(kMapStepPx, std::abs(remY));
            m_petPxY += (remY > 0.0) ? moveY : -moveY;
            m_petDir = (remY < 0.0) ? 1 : 0;
        }
        m_petFrame = (m_petFrame + 1) % 4;

        if (std::abs(targetPxX - m_petPxX) < 0.001 && std::abs(targetPxY - m_petPxY) < 0.001) {
            m_petPxX = targetPxX;
            m_petPxY = targetPxY;
            m_petTileX = m_stepTargetTileX;
            m_petTileY = m_stepTargetTileY;

            const MapItemDef* steppedPortal = nullptr;
            for (const auto& item : m_map.items) {
                if (item.enable == 1 && item.itemType == 3 && item.targetMapId > 0 &&
                    (item.containsTile(m_petTileX, m_petTileY) ||
                     (m_petTileX == item.walkToX && m_petTileY == item.walkToY))) {
                    steppedPortal = &item;
                    break;
                }
            }
            if (!steppedPortal) {
                m_suppressPortalUntilMoved = false;
            }

            // Step-collision with map monsters (QScreenWindows.c:2202-2208)
            for (size_t mi = 0; mi < m_mapMonsters.size(); ++mi) {
                const auto& mon = m_mapMonsters[mi];
                if (mon.enable != 0 &&
                    m_petTileX >= mon.tileX && m_petTileX < mon.tileX + mon.cellW &&
                    m_petTileY >= mon.tileY && m_petTileY < mon.tileY + mon.cellH) {
                    stopWalking(true);
                    m_walkPath.clear();
                    m_pendingAction = PendingMapAction{};
                    triggerMonsterEncounter(static_cast<int>(mi));
                    return;
                }
            }

            // Step-collision with MapRANDOMPOS (4) & MapTRIGGEREVENT (6) (QScreenWindows.c:2202-2208)
            for (size_t ei = 0; ei < m_mapEvents.size(); ++ei) {
                const auto& ev = m_mapEvents[ei];
                if (ev.enable == 0) continue;
                bool hit = false;
                if (ev.itemType == 4 && m_petTileX == ev.posX && m_petTileY == ev.posY) {
                    hit = true;
                } else if (ev.itemType == 6 && ev.visible != 0) {
                    int cw = std::max(1, (ev.w + m_map.gridWidth / 2) / std::max(1, m_map.gridWidth));
                    int ch = std::max(1, (ev.h + m_map.gridHeight / 2) / std::max(1, m_map.gridHeight));
                    if ((m_petTileX == ev.walkToX && m_petTileY == ev.walkToY) ||
                        (m_petTileX >= ev.posX && m_petTileX < ev.posX + cw &&
                         m_petTileY >= ev.posY && m_petTileY < ev.posY + ch)) {
                        hit = true;
                    }
                }
                if (hit) {
                    triggerMapEvent(static_cast<int>(ei));
                    return;
                }
            }

            if (!m_walkPath.empty()) {
                auto next = m_walkPath.front();
                m_walkPath.pop_front();
                m_stepTargetTileX = next.first;
                m_stepTargetTileY = next.second;
                int dx = m_stepTargetTileX - m_petTileX;
                int dy = m_stepTargetTileY - m_petTileY;
                if (std::abs(dx) >= std::abs(dy)) m_petDir = (dx < 0) ? 2 : 3;
                else m_petDir = (dy < 0) ? 1 : 0;
            } else {
                m_isWalking = false;
                m_petFrame = 0;
                m_walkStepAccum = 0.0;

                if (m_pendingAction.kind != PendingMapAction::Kind::None) {
                    executePendingMapAction();
                    return;
                }
                if (!m_suppressPortalUntilMoved && steppedPortal != nullptr) {
                    enterMap(steppedPortal->targetMapId, steppedPortal->destX, steppedPortal->destY);
                    return;
                }
            }
        }
    }
}

void App::update(double dt) {
    if (m_scene == SceneKind::VideoPlayer) {
        m_videoPlayer.update(dt);
        if (m_videoPlayer.isFinished()) {
            finishVideo();
        }
        return;
    }

    if (m_scene == SceneKind::CreateTip) {
        if (m_createTipAutoScroll) {
            int maxScroll = std::max(0, static_cast<int>(m_createTipLines.size()) * kCreateTipLineH - kCreateTipBoxH);
            m_createTipScrollPx += 20.0 * dt;
            if (m_createTipScrollPx >= maxScroll) {
                m_createTipScrollPx = static_cast<double>(maxScroll);
                m_createTipAutoScroll = false;
            }
        }
        return;
    }

    m_mailBlinkTimer += dt;
    if (m_mailBlinkTimer >= 0.5) {
        m_mailBlinkTimer = 0.0;
        m_mailBlinkVisible = !m_mailBlinkVisible;
    }

    m_entityAnimTimer += dt;
    if (m_entityAnimTimer >= 0.35) {
        m_entityAnimTimer = 0.0;
        ++m_entityAnimTick;
    }

    if (m_shopInfoTimer > 0.0) {
        m_shopInfoTimer = std::max(0.0, m_shopInfoTimer - dt);
    }

    if (m_upgradeModal == UpgradeModal::Congratulation) {
        m_upgradeFrameTimer += dt;
        while (m_upgradeFrameTimer >= 0.1) {
            m_upgradeFrameTimer -= 0.1;
            ++m_upgradeFrame;
            if (m_upgradeFrame >= 46) {
                m_upgradeFrame = 28;
                m_upgradeCanClose = true;
            }
        }
    }

    if (m_hasLoadedPet && (m_scene == SceneKind::HomeRoom || m_scene == SceneKind::MapView)) {
        m_statDecayTimer += dt;
        if (m_statDecayTimer >= 3600.0) {
            int hours = static_cast<int>(m_statDecayTimer / 3600.0);
            m_statDecayTimer -= static_cast<double>(hours) * 3600.0;
            applyOnlineDecayHours(hours);
        }
    }

    if ((m_scene == SceneKind::HomeRoom || m_scene == SceneKind::MapView) &&
        m_hudOverlay == HudOverlay::MiniGame) {
        m_miniGames.update(dt);
        return;
    }

    if (m_scene == SceneKind::HomeRoom) {
        m_homeEnterElapsedSec += dt;
        updateHomeWalking(dt);
        if (!isHomeFirstIn() && m_hudOverlay == HudOverlay::None && !m_menuOpen &&
            m_upgradeModal == UpgradeModal::None && !m_homeWalking &&
            m_homeActivity == HomeActivity::None && !m_opts.smokeTest) {
            m_homeDialogTimer += dt;
            if (m_homeDialogTimer >= m_homeDialogInterval) {
                m_homeDialogTimer = 0.0;
                m_homeDialogInterval = 180.0;
                if (evaluateHomeDialogEvent(m_homeDialogType, m_homeDialogTextUtf8)) {
                    m_hudOverlay = HudOverlay::HomeDialog;
                }
            }
        }
    } else if (m_scene == SceneKind::MapView) {
        if (m_hudOverlay == HudOverlay::BattlePreview) {
            updateEncounter(dt);
            return;
        }
        updateMapWalking(dt);
    }
}

void App::renderVideoPlayer() {
    m_videoPlayer.render(m_renderer, kLogicalW, kLogicalH);
}

void App::renderStartMenu() {
    SDL_Rect full{0, 0, kLogicalW, kLogicalH};
    if (m_startBackTex) SDL_RenderCopy(m_renderer, m_startBackTex, nullptr, &full);

    int hw = 0, hh = 0;
    m_text.measureText("haohao", 14, true, 0, hw, hh);
    const int hx = 269 - hw;
    const int hy = 5;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            m_text.drawText(m_renderer, "haohao", hx + dx, hy + dy, 14,
                            SDL_Color{114, 21, 21, 255}, true, 0, false);
        }
    }
    m_text.drawText(m_renderer, "haohao", hx, hy, 14,
                    SDL_Color{255, 255, 255, 255}, true, 0, false);

    for (size_t i = 0; i < m_startButtons.size(); ++i) {
        const UiButton& b = m_startButtons[i];
        bool isPressed = (static_cast<int>(i) == m_pressedBtn);
        bool isFocused = (static_cast<int>(i) == m_focusedBtn);
        SDL_Texture* tex = (isPressed || isFocused) ? b.pressTex : b.originTex;
        SDL_Rect dst{b.x, b.y, b.w, b.h};
        if (tex) SDL_RenderCopy(m_renderer, tex, nullptr, &dst);
        if (isFocused) {
            SDL_SetRenderDrawColor(m_renderer, 255, 230, 90, 220);
            SDL_RenderDrawRect(m_renderer, &dst);
        }
    }
}

void App::renderHelpViewer() {
    SDL_Rect full{0, 0, kLogicalW, kLogicalH};
    if (m_helpTex) SDL_RenderCopy(m_renderer, m_helpTex, nullptr, &full);
}

void App::renderCreateTip() {
    SDL_Rect full{0, 0, kLogicalW, kLogicalH};
    if (SDL_Texture* bg = loadTextureFile("icons/new_create_tip_back.png")) {
        SDL_RenderCopy(m_renderer, bg, nullptr, &full);
    }

    SDL_Rect clip{kCreateTipBoxX, kCreateTipBoxY, kCreateTipBoxW, kCreateTipBoxH};
    SDL_RenderSetClipRect(m_renderer, &clip);
    int scrollY = static_cast<int>(std::lround(m_createTipScrollPx));
    for (size_t i = 0; i < m_createTipLines.size(); ++i) {
        int y = kCreateTipBoxY + static_cast<int>(i) * kCreateTipLineH - scrollY;
        if (y + kCreateTipLineH < kCreateTipBoxY || y > kCreateTipBoxY + kCreateTipBoxH) continue;
        m_text.drawText(m_renderer, m_createTipLines[i], kCreateTipBoxX, y, 12,
                        SDL_Color{255, 255, 0, 255}, false, 0, false);
    }
    SDL_RenderSetClipRect(m_renderer, nullptr);

    if (SDL_Texture* track = loadTextureFile("icons/public/scrollBar_track.png")) {
        SDL_Rect dst{kCreateTipScrollX, kCreateTipScrollTrackY, 16, kCreateTipScrollTrackH};
        SDL_RenderCopy(m_renderer, track, nullptr, &dst);
    }
    if (SDL_Texture* up = loadTextureFile("icons/public/scrollBar_up.png")) {
        SDL_Rect dstUp{kCreateTipScrollX, 60, 16, 16};
        SDL_RenderCopy(m_renderer, up, nullptr, &dstUp);
        SDL_Rect dstDn{kCreateTipScrollX, 168, 16, 16};
        SDL_RenderCopyEx(m_renderer, up, nullptr, &dstDn, 0.0, nullptr, SDL_FLIP_VERTICAL);
    }
    if (SDL_Texture* slider = loadTextureFile("icons/public/scrollBar_slider.png")) {
        int maxScroll = std::max(0, static_cast<int>(m_createTipLines.size()) * kCreateTipLineH - kCreateTipBoxH);
        int travel = kCreateTipScrollTrackH - kCreateTipSliderH;
        int sliderY = kCreateTipScrollTrackY +
                      ((maxScroll > 0) ? static_cast<int>(std::lround(m_createTipScrollPx * travel / maxScroll)) : 0);
        SDL_Rect dst{kCreateTipScrollX, sliderY, 16, kCreateTipSliderH};
        SDL_RenderCopy(m_renderer, slider, nullptr, &dst);
    }

    struct TipBtn { int x, y, w, h; const char* orig; const char* press; };
    static constexpr TipBtn btns[3] = {
        {19,  201, 87, 26, "icons/btn_origin_new_create_tip_quit.png",  "icons/btn_press_new_create_tip_quit.png"},
        {116, 201, 87, 26, "icons/btn_origin_new_create_self.png",      "icons/btn_press_new_create_self.png"},
        {214, 201, 87, 26, "icons/btn_origin_new_create_recommend.png", "icons/btn_press_new_create_recommend.png"},
    };
    for (int i = 0; i < 3; ++i) {
        if (SDL_Texture* t = loadTextureFile(m_createTipPressedBtn == i ? btns[i].press : btns[i].orig)) {
            SDL_Rect r{btns[i].x, btns[i].y, btns[i].w, btns[i].h};
            SDL_RenderCopy(m_renderer, t, nullptr, &r);
        }
    }
}

void App::renderCreateSelf() {
    SDL_Rect full{0, 0, kLogicalW, kLogicalH};
    std::string bgPath = "icons/new_create_self_back_" + std::to_string(std::clamp(m_createSelfPetId, 1, 3)) + ".png";
    if (SDL_Texture* bg = loadTextureFile(bgPath)) {
        SDL_RenderCopy(m_renderer, bg, nullptr, &full);
    }

    auto drawTriState = [&](int idx, int x, int y, int w, int h, bool enabled,
                            const char* orig, const char* press, const char* dis) {
        const char* path = !enabled ? dis : (m_createSelfPressedBtn == idx ? press : orig);
        if (SDL_Texture* t = loadTextureFile(path)) {
            SDL_Rect r{x, y, w, h};
            SDL_RenderCopy(m_renderer, t, nullptr, &r);
        }
    };
    drawTriState(0, 6, 85, 20, 42, m_createSelfPetId > 1,
                 "icons/btn_origin_new_create_self_prev.png",
                 "icons/btn_press_new_create_self_prev.png",
                 "icons/btn_disable_new_create_self_prev.png");
    drawTriState(1, 294, 85, 20, 42, m_createSelfPetId < 3,
                 "icons/btn_origin_new_create_self_next.png",
                 "icons/btn_press_new_create_self_next.png",
                 "icons/btn_disable_new_create_self_next.png");
    drawTriState(2, 50, 203, 62, 26, true,
                 "icons/btn_origin_new_create_self_quit.png",
                 "icons/btn_press_new_create_self_quit.png",
                 "icons/btn_origin_new_create_self_quit.png");
    drawTriState(3, 206, 203, 62, 26, true,
                 "icons/btn_origin_new_create_self_ok.png",
                 "icons/btn_press_new_create_self_ok.png",
                 "icons/btn_origin_new_create_self_ok.png");
}

void App::renderCreateRecommend() {
    SDL_Rect full{0, 0, kLogicalW, kLogicalH};
    if (SDL_Texture* bg = loadTextureFile("icons/new_create_recommend_back.png")) {
        SDL_RenderCopy(m_renderer, bg, nullptr, &full);
    }

    for (int i = 0; i < 4; ++i) {
        const auto& g = kRecommendGroups[static_cast<size_t>(i)];
        SDL_Rect box{g.x, g.y, 100, 22};
        SDL_SetRenderDrawColor(m_renderer, 250, 245, 230, 255);
        SDL_RenderFillRect(m_renderer, &box);
        SDL_SetRenderDrawColor(m_renderer, 120, 90, 50, 255);
        SDL_RenderDrawRect(m_renderer, &box);

        SDL_Rect arrow{g.x + 82, g.y + 1, 17, 20};
        SDL_SetRenderDrawColor(m_renderer, 215, 200, 170, 255);
        SDL_RenderFillRect(m_renderer, &arrow);
        m_text.drawText(m_renderer, "v", g.x + 87, g.y + 4, 11, SDL_Color{60, 40, 20, 255}, false, 0, false);

        const char* curLabel = g.labels[static_cast<size_t>(m_recIndices[static_cast<size_t>(i)])];
        m_text.drawText(m_renderer, curLabel, g.x + 5, g.y + 4, 12, SDL_Color{30, 20, 10, 255}, false, 76, false);
    }

    if (SDL_Texture* qt = loadTextureFile(m_recPressedBtn == 0
                                              ? "icons/btn_press_new_create_self_quit.png"
                                              : "icons/btn_origin_new_create_self_quit.png")) {
        SDL_Rect r{50, 202, 65, 26};
        SDL_RenderCopy(m_renderer, qt, nullptr, &r);
    }
    if (SDL_Texture* ot = loadTextureFile(m_recPressedBtn == 1
                                              ? "icons/btn_press_new_create_recommend_ok.png"
                                              : "icons/btn_origin_new_create_recommend_ok.png")) {
        SDL_Rect r{206, 202, 65, 26};
        SDL_RenderCopy(m_renderer, ot, nullptr, &r);
    }

    if (m_recOpenCombo >= 0 && m_recOpenCombo < 4) {
        const auto& g = kRecommendGroups[static_cast<size_t>(m_recOpenCombo)];
        for (int opt = 0; opt < g.count; ++opt) {
            bool sel = (m_recIndices[static_cast<size_t>(m_recOpenCombo)] == opt);
            SDL_Rect row{g.x, g.y + 22 + opt * 18, 100, 18};
            SDL_SetRenderDrawColor(m_renderer, sel ? 70 : 252, sel ? 130 : 248, sel ? 200 : 235, 255);
            SDL_RenderFillRect(m_renderer, &row);
            SDL_SetRenderDrawColor(m_renderer, 120, 90, 50, 255);
            SDL_RenderDrawRect(m_renderer, &row);
            SDL_Color tc = sel ? SDL_Color{255, 255, 255, 255} : SDL_Color{30, 20, 10, 255};
            m_text.drawText(m_renderer, g.labels[static_cast<size_t>(opt)], row.x + 5, row.y + 2, 12, tc, false, 90, false);
        }
    }
}

void App::renderStatusBar(int x, int y, int val, int maxVal) {
    int safeMax = std::max(1, maxVal);
    double ratio = static_cast<double>(val) / static_cast<double>(safeMax);
    SDL_Texture* tex = nullptr;
    if (val > safeMax) {
        tex = m_hudBarRedTex;
    } else if (ratio >= 0.5) {
        tex = m_hudBarBlueTex;
    } else if (ratio >= 0.2) {
        tex = m_hudBarYellowTex;
    } else {
        tex = m_hudBarRedTex;
    }
    if (!tex) return;
    int bw = 0, bh = 0;
    SDL_QueryTexture(tex, nullptr, nullptr, &bw, &bh);
    int fillW = (val > safeMax) ? bw : std::clamp((bw * val) / safeMax, 0, bw);
    if (fillW <= 0) return;
    SDL_Rect src{0, 0, fillW, bh};
    SDL_Rect dst{x, y, fillW, bh};
    SDL_RenderCopy(m_renderer, tex, &src, &dst);
}

void App::renderPropertyList() {
    SDL_Rect full{0, 0, kLogicalW, kLogicalH};
    if (SDL_Texture* bg = loadTextureFile("icons/game_property_list_back.png")) {
        SDL_RenderCopy(m_renderer, bg, nullptr, &full);
    }

    std::string portPath = "icons/portrait/pet" + std::to_string(std::clamp(m_petSpecies, 1, 3)) + "_level_1.png";
    int pw = 90, ph = 90;
    if (SDL_Texture* pt = loadTextureFile(portPath, &pw, &ph)) {
        SDL_Rect pdst{45, 70, pw, ph};
        SDL_RenderCopy(m_renderer, pt, nullptr, &pdst);
    }

    if (m_nicknameEditing) {
        SDL_Rect editBox{187, 23, 90, 24};
        SDL_SetRenderDrawColor(m_renderer, 255, 255, 255, 255);
        SDL_RenderFillRect(m_renderer, &editBox);
        SDL_SetRenderDrawColor(m_renderer, 60, 110, 180, 255);
        SDL_RenderDrawRect(m_renderer, &editBox);
        m_text.drawText(m_renderer, m_nicknameEditBuf + "|", 191, 27, 12,
                        SDL_Color{20, 20, 20, 255}, false, 84, false);
    } else {
        m_text.drawText(m_renderer, m_petNameUtf8, 191, 25, 12,
                        SDL_Color{255, 255, 255, 255}, true, 88, false);
    }

    m_text.drawText(m_renderer, std::to_string(m_petLevel), 200, 56, 12,
                    SDL_Color{255, 255, 255, 255}, true, 60, false);

    // 5 bars: hunger, cleanness, health, mood, friendly (game_property_list.c:347-360)
    renderStatusBar(188, 92, m_petHunger, m_petMaxHunger);
    renderStatusBar(188, 112, m_petCleanness, m_petMaxCleanness);
    renderStatusBar(188, 132, m_petHealth, m_petMaxHealth);
    renderStatusBar(188, 152, m_petMood, m_petMaxMood);
    renderStatusBar(188, 172, m_petDear, m_petMaxDear);

    if (SDL_Texture* et = loadTextureFile(m_propPressedBtn == 0
                                              ? "icons/btn_press_nickname_edit.png"
                                              : "icons/btn_origin_nickname_edit.png")) {
        SDL_Rect r{279, 24, 22, 22};
        SDL_RenderCopy(m_renderer, et, nullptr, &r);
    }
    if (SDL_Texture* qt = loadTextureFile(m_propPressedBtn == 1
                                              ? "icons/btn_press_game_quit.png"
                                              : "icons/btn_origin_game_quit.png")) {
        SDL_Rect r{18, 201, 87, 26};
        SDL_RenderCopy(m_renderer, qt, nullptr, &r);
    }
    if (SDL_Texture* rt = loadTextureFile(m_propPressedBtn == 2
                                              ? "icons/btn_press_game_recreate.png"
                                              : "icons/btn_origin_game_recreate.png")) {
        SDL_Rect r{116, 201, 87, 26};
        SDL_RenderCopy(m_renderer, rt, nullptr, &r);
    }
    if (SDL_Texture* st = loadTextureFile(m_propPressedBtn == 3
                                              ? "icons/btn_press_game_start.png"
                                              : "icons/btn_origin_game_start.png")) {
        SDL_Rect r{214, 201, 87, 26};
        SDL_RenderCopy(m_renderer, st, nullptr, &r);
    }

    if (m_recreateConfirmOpen) {
        if (SDL_Texture* rbg = loadTextureFile("icons/recreate_again.png")) {
            SDL_RenderCopy(m_renderer, rbg, nullptr, &full);
        }
        if (SDL_Texture* okT = loadTextureFile(m_propPressedBtn == 10
                                                   ? "icons/btn_press_new_create_self_ok.png"
                                                   : "icons/btn_origin_new_create_self_ok.png")) {
            SDL_Rect r{91, 153, 62, 26};
            SDL_RenderCopy(m_renderer, okT, nullptr, &r);
        }
        if (SDL_Texture* clT = loadTextureFile(m_propPressedBtn == 11
                                                   ? "icons/btn_press_new_create_self_quit.png"
                                                   : "icons/btn_origin_new_create_self_quit.png")) {
            SDL_Rect r{164, 153, 62, 26};
            SDL_RenderCopy(m_renderer, clT, nullptr, &r);
        }
    }
}

void App::renderNwfViewer() {
    m_nwfPlayer.render(m_renderer, kLogicalW, kLogicalH);
}

void App::renderHomeRoom() {
    auto drawRoomDecorItem = [&](const HomeItemDef& hi) {
        int fw = 32, fh = 32;
        if (SDL_Texture* tex = getRessPicTexture("decorate.bin", static_cast<uint32_t>(hi.pictureId), &fw, &fh)) {
            SDL_Rect dst{hi.roomX, hi.roomY, fw, fh};
            SDL_RenderCopy(m_renderer, tex, nullptr, &dst);

            if (hi.id == 17039365 || (hi.id & 0xff0000) == 0x40000) {
                SDL_Texture* dp = (m_homeRoomIdx != 1) ? m_doorPalorTex
                                : (hi.roomX < 160)   ? m_doorBathTex
                                                     : m_doorBedTex;
                if (dp) {
                    int dw = 24, dh = 12;
                    SDL_QueryTexture(dp, nullptr, nullptr, &dw, &dh);
                    SDL_Rect ddst{hi.roomX + (fw - dw) / 2, hi.roomY, dw, dh};
                    SDL_RenderCopy(m_renderer, dp, nullptr, &ddst);
                }
            }
        }
    };

    // Layer 1: Wallpaper (y: 0..159) & Floor (y: 160..239)
    for (const auto& hi : m_homeItems) {
        if (hi.room != m_homeRoomIdx) continue;
        if ((hi.id & 0xff0000) == 0 || hi.position == 4) {
            int tw = 64, th = 64;
            if (SDL_Texture* tex = getRessPicTexture("decorate.bin", static_cast<uint32_t>(hi.pictureId), &tw, &th)) {
                for (int y = 0; y < 160; y += std::max(1, th)) {
                    for (int x = 0; x < kLogicalW; x += std::max(1, tw)) {
                        SDL_Rect dst{x, y, tw, th};
                        SDL_RenderCopy(m_renderer, tex, nullptr, &dst);
                    }
                }
            }
        } else if ((hi.id & 0xff0000) == 0x10000 || hi.position == 5) {
            int tw = 64, th = 64;
            if (SDL_Texture* tex = getRessPicTexture("decorate.bin", static_cast<uint32_t>(hi.pictureId), &tw, &th)) {
                for (int y = 160; y < kLogicalH; y += std::max(1, th)) {
                    for (int x = 0; x < kLogicalW; x += std::max(1, tw)) {
                        SDL_Rect dst{x, y, tw, th};
                        SDL_RenderCopy(m_renderer, tex, nullptr, &dst);
                    }
                }
            }
        }
    }

    // Layer 2: Ceiling / Wall / Doors
    for (const auto& hi : m_homeItems) {
        if (hi.room != m_homeRoomIdx || homeItemLayer(hi.position) != 2) continue;
        drawRoomDecorItem(hi);
    }

    // Layer 3: Back-floor furniture, Bed, Bathtub
    for (const auto& hi : m_homeItems) {
        if (hi.room != m_homeRoomIdx || homeItemLayer(hi.position) != 3) continue;
        drawRoomDecorItem(hi);
    }

    // Parlor exit door (home_outPort)
    if (m_homeRoomIdx == 1) {
        if (m_homeOutPortTex) {
            int ow = 48, oh = 30;
            SDL_QueryTexture(m_homeOutPortTex, nullptr, nullptr, &ow, &oh);
            SDL_Rect odst{5, 205, ow, oh};
            SDL_RenderCopy(m_renderer, m_homeOutPortTex, nullptr, &odst);
        }
        SDL_Texture* anim = m_homeOutPortAnimTex[static_cast<size_t>(m_entityAnimTick) % 3];
        if (anim) {
            int aw = 48, ah = 30;
            SDL_QueryTexture(anim, nullptr, nullptr, &aw, &ah);
            SDL_Rect adst{5, 205, aw, ah};
            SDL_RenderCopy(m_renderer, anim, nullptr, &adst);
        }
    }

    // Pet sprite (hidden during decorate mode, matching T_room.c:4260)
    if (!m_homeDecorateMode) {
        bool renderingActivity = false;
        if (m_homeActivity != HomeActivity::None && m_homeActivityItemIdx >= 0 &&
            static_cast<size_t>(m_homeActivityItemIdx) < m_homeItems.size()) {
            const auto& hi = m_homeItems[static_cast<size_t>(m_homeActivityItemIdx)];
            if (hi.room == m_homeRoomIdx) {
                renderingActivity = true;
                int fw = 80, fh = 128;
                SDL_Texture* furnTex = getRessPicTexture("decorate.bin", static_cast<uint32_t>(hi.pictureId), &fw, &fh);
                int petX = hi.roomX + (fw - m_petFrameW) / 2;
                int petY = 160 - (m_petFrameH * 2) / 3;
                if (SDL_Texture* petTex = m_petFrames[0][0]) {
                    SDL_Rect petDst{petX, petY, m_petFrameW, m_petFrameH};
                    SDL_RenderCopy(m_renderer, petTex, nullptr, &petDst);
                }
                int cutY = 160 - hi.roomY;
                if (furnTex && cutY >= 0 && cutY < fh) {
                    SDL_Rect fsrc{0, cutY, fw, fh - cutY};
                    SDL_Rect fdst{hi.roomX, 160, fw, fh - cutY};
                    SDL_RenderCopy(m_renderer, furnTex, &fsrc, &fdst);
                }
                if (m_homeActivity == HomeActivity::Sleeping) {
                    if (m_sleepTrackTex) {
                        int tw = 115, th = 25;
                        SDL_QueryTexture(m_sleepTrackTex, nullptr, nullptr, &tw, &th);
                        SDL_Rect trackDst{205, 185, tw, th};
                        SDL_RenderCopy(m_renderer, m_sleepTrackTex, nullptr, &trackDst);
                    }
                    if (m_hudBarBlueTex) {
                        int bw = 60, bh = 8;
                        SDL_QueryTexture(m_hudBarBlueTex, nullptr, nullptr, &bw, &bh);
                        int energyW = std::clamp((bw * m_petEnergy) / std::max(1, m_petMaxEnergy), 0, bw);
                        if (energyW > 0) {
                            SDL_Rect bsrc{0, 0, energyW, bh};
                            SDL_Rect bdst{247, 194, energyW, bh};
                            SDL_RenderCopy(m_renderer, m_hudBarBlueTex, &bsrc, &bdst);
                        }
                    }
                }
            }
        }
        if (!renderingActivity) {
            SDL_Texture* petTex = m_petFrames[static_cast<size_t>(m_petDir)][static_cast<size_t>(m_petFrame)];
            if (petTex) {
                int drawX = static_cast<int>(std::lround(m_homePetX)) - m_petFrameW / 2;
                int drawY = static_cast<int>(std::lround(m_homePetY)) - m_petFrameH;
                SDL_Rect petDst{drawX, drawY, m_petFrameW, m_petFrameH};
                SDL_RenderCopy(m_renderer, petTex, nullptr, &petDst);
            }
        }
    }

    // Layer 4: Foreground floor decorations drawn OVER pet
    for (const auto& hi : m_homeItems) {
        if (hi.room != m_homeRoomIdx || homeItemLayer(hi.position) != 4) continue;
        drawRoomDecorItem(hi);
    }

    if (m_homeDecorateMode) {
        if (SDL_Texture* okTex = loadTextureFile("icons/btn_origin_home_ok.png")) {
            SDL_Rect okDst{255, 210, 65, 30};
            SDL_RenderCopy(m_renderer, okTex, nullptr, &okDst);
        }
        if (m_homeMoveArrowsVisible) {
            if (m_homeCanMoveLeft) {
                if (SDL_Texture* lt = loadTextureFile("icons/btn_origin_left_arrow.png")) {
                    SDL_RenderCopy(m_renderer, lt, nullptr, &m_homeLeftArrowRect);
                }
            }
            if (m_homeCanMoveRight) {
                if (SDL_Texture* rt = loadTextureFile("icons/btn_origin_right_arrow.png")) {
                    SDL_RenderCopy(m_renderer, rt, nullptr, &m_homeRightArrowRect);
                }
            }
        }
        if (m_homeOperateMenuOpen && m_homeDecorSelectedIdx >= 0 &&
            m_homeDecorSelectedIdx < static_cast<int>(m_homeItems.size())) {
            bool canMove = (m_homeItems[static_cast<size_t>(m_homeDecorSelectedIdx)].moved != 0);
            const char* pMove = canMove ? "icons/menu_operate_move_origin.png" : "icons/menu_operate_move_disable.png";
            const char* pRepl = !canMove ? "icons/menu_operate_replace_origin.png" : "icons/menu_operate_replace_disable.png";
            const char* pDel = canMove ? "icons/menu_operate_delete_origin.png" : "icons/menu_operate_delete_disable.png";
            const char* paths[3] = {pMove, pRepl, pDel};
            for (int row = 0; row < 3; ++row) {
                if (SDL_Texture* mt = loadTextureFile(paths[row])) {
                    SDL_Rect mdst{m_homeOperateMenuX, m_homeOperateMenuY + row * 18, 39, 18};
                    SDL_RenderCopy(m_renderer, mt, nullptr, &mdst);
                }
            }
        }
    } else {
        renderPopupHud(kHomeMenuBtnX, kHomeMenuBtnY, kHomePopBarX, kHomePopBarY, true);
    }
    if (isHomeFirstIn() && m_mailBlinkVisible && m_mailHintTex) {
        SDL_Rect mdst{0, kLogicalH - m_mailHintH, m_mailHintW, m_mailHintH};
        SDL_RenderCopy(m_renderer, m_mailHintTex, nullptr, &mdst);
    }
    if (m_hudOverlay != HudOverlay::None) {
        renderHudOverlay();
    } else if (m_homeTipOpen) {
        int tw = 200, th = 100;
        if (m_tipBlankTex) {
            SDL_QueryTexture(m_tipBlankTex, nullptr, nullptr, &tw, &th);
            SDL_Rect dst{(kLogicalW - tw) / 2, (kLogicalH - th) / 2, tw, th};
            SDL_RenderCopy(m_renderer, m_tipBlankTex, nullptr, &dst);
        }
        for (size_t i = 0; i < m_homeTipLines.size(); ++i) {
            m_text.drawText(m_renderer, m_homeTipLines[i], 160, 114 + static_cast<int>(i) * 16, 12,
                            SDL_Color{255, 255, 255, 255}, true, 0, true);
        }
        if (m_tipCloseOriginTex) {
            SDL_Rect cdst{229, 79, 20, 20};
            SDL_RenderCopy(m_renderer, m_tipCloseOriginTex, nullptr, &cdst);
        }
    }
}

void App::renderMapView() {
    if (!m_mapBgTex) return;

    int camX = 0, camY = 0;
    getCameraOrigin(camX, camY);

    SDL_Rect src{camX, camY, std::min(kLogicalW, m_map.picWidth), std::min(kLogicalH, m_map.picHeight)};
    SDL_Rect dst{0, 0, src.w, src.h};
    SDL_RenderCopy(m_renderer, m_mapBgTex, &src, &dst);

    // Ground layer: non-blocking portal markers / flat decorations (ItemType 7 with Enable=0)
    for (const auto& npc : m_mapNpcs) {
        if (npc.itemType != 7 || npc.enable != 0 || npc.frames.empty()) continue;
        SDL_Texture* nf = npc.frames[static_cast<size_t>(m_entityAnimTick) % npc.frames.size()];
        if (!nf) continue;
        SDL_Rect ndst{npc.posX * m_map.gridWidth - camX, npc.posY * m_map.gridHeight - camY,
                      npc.frameW, npc.frameH};
        SDL_RenderCopy(m_renderer, nf, nullptr, &ndst);
    }

    // Visible MapTRIGGEREVENT (ItemType 6) icons (MapTRIGGEREVENT::DrawToScreen)
    for (const auto& ev : m_mapEvents) {
        if (ev.itemType != 6 || ev.visible == 0 || !ev.tex) continue;
        SDL_Rect edst{ev.posX * m_map.gridWidth - camX, ev.posY * m_map.gridHeight - camY,
                      ev.w, ev.h};
        SDL_RenderCopy(m_renderer, ev.tex, nullptr, &edst);
    }

    // Y-sorted render list (NPCs + Blocking Decorations + Visible Fixed Monsters + Player Pet)
    struct DrawEntity {
        int footY;
        SDL_Texture* tex;
        SDL_Rect dst;
    };
    std::vector<DrawEntity> drawList;
    drawList.reserve(m_mapNpcs.size() + m_mapMonsters.size() + 1);

    for (const auto& npc : m_mapNpcs) {
        if ((npc.itemType == 7 && npc.enable == 0) || npc.frames.empty()) continue;
        SDL_Texture* nf = npc.frames[static_cast<size_t>(m_entityAnimTick) % npc.frames.size()];
        if (!nf) continue;
        int dx = npc.posX * m_map.gridWidth - camX;
        int dy = npc.posY * m_map.gridHeight - camY;
        drawList.push_back({dy + npc.frameH, nf, SDL_Rect{dx, dy, npc.frameW, npc.frameH}});
    }

    for (const auto& mon : m_mapMonsters) {
        if (mon.enable == 0 || !mon.visible || mon.frames.empty()) continue;
        SDL_Texture* mf = mon.frames[static_cast<size_t>(m_entityAnimTick) % mon.frames.size()];
        if (!mf) continue;
        int dx = mon.tileX * m_map.gridWidth - camX;
        int dy = mon.tileY * m_map.gridHeight - camY;
        drawList.push_back({dy + mon.frameH, mf, SDL_Rect{dx, dy, mon.frameW, mon.frameH}});
    }

    if (SDL_Texture* petTex = m_petFrames[static_cast<size_t>(m_petDir)][static_cast<size_t>(m_petFrame)]) {
        int dx = static_cast<int>(std::lround(m_petPxX)) + m_map.gridWidth / 2 - m_petFrameW / 2 - camX;
        int dy = static_cast<int>(std::lround(m_petPxY)) + m_map.gridHeight - m_petFrameH - camY;
        drawList.push_back({dy + m_petFrameH, petTex, SDL_Rect{dx, dy, m_petFrameW, m_petFrameH}});
    }

    std::stable_sort(drawList.begin(), drawList.end(),
                     [](const DrawEntity& a, const DrawEntity& b) { return a.footY < b.footY; });
    for (const auto& e : drawList) {
        SDL_RenderCopy(m_renderer, e.tex, nullptr, &e.dst);
    }

    if (isMapFirstIn() && (m_entityAnimTick & 1) == 1 && m_mailHintTex) {
        SDL_Rect mdst{0, kLogicalH - m_mailHintH, m_mailHintW, m_mailHintH};
        SDL_RenderCopy(m_renderer, m_mailHintTex, nullptr, &mdst);
    }

    renderPopupHud(kMapMenuBtnX, kMapMenuBtnY, kMapPopBarX, kMapPopBarY, false);
    if (m_hudOverlay != HudOverlay::None) renderHudOverlay();
}

void App::renderPopupHud(int btnX, int btnY, int barX, int barY, bool includeDecorate) {
    if (m_menuOpen) {
        int slot = 0;
        for (size_t i = 0; i < m_popMenuButtons.size(); ++i) {
            if (!includeDecorate && i == 2) continue;
            const UiButton& b = m_popMenuButtons[i];
            bool active = (static_cast<int>(i) == m_menuPressedIdx);
            SDL_Texture* tex = active ? b.pressTex : b.originTex;
            SDL_Rect dst{barX + slot * kPopItemW, barY, kPopItemW, kPopItemH};
            if (tex) SDL_RenderCopy(m_renderer, tex, nullptr, &dst);
            ++slot;
        }
    }

    SDL_Texture* menuTex = m_menuBtnPressed ? m_menuBtnPressTex : m_menuBtnOriginTex;
    if (menuTex) {
        SDL_Rect dst{btnX, btnY, kMenuBtnW, kMenuBtnH};
        SDL_RenderCopy(m_renderer, menuTex, nullptr, &dst);
    }
}

void App::renderNpcDialogOverlay() {
    if (m_activeNpcHeadTex) {
        int hw = kLogicalW, hh = kLogicalH;
        SDL_QueryTexture(m_activeNpcHeadTex, nullptr, nullptr, &hw, &hh);
        SDL_Rect hdst{kLogicalW - hw, 0, hw, hh};
        SDL_RenderCopy(m_renderer, m_activeNpcHeadTex, nullptr, &hdst);
    }
    SDL_Rect full{0, 0, kLogicalW, kLogicalH};
    if (m_dialogBackTex) SDL_RenderCopy(m_renderer, m_dialogBackTex, nullptr, &full);
    m_text.drawText(m_renderer, m_activeNpcNameUtf8, 49, 136, 13, SDL_Color{255, 255, 255, 255}, true, 0, true);
    for (int i = 0; i < 4; ++i) {
        size_t idx = static_cast<size_t>(m_npcDialogPageStart + i);
        if (idx >= m_npcDialogLines.size()) break;
        m_text.drawText(m_renderer, m_npcDialogLines[idx], 9, 166 + i * 18, 12,
                        SDL_Color{255, 255, 255, 255}, false, 0, false);
    }
    SDL_Texture* nextTex = (m_entityAnimTick % 2 == 0) ? m_dialogNextOriginTex : m_dialogNextPressTex;
    if (nextTex) {
        int nw = 16, nh = 16;
        SDL_QueryTexture(nextTex, nullptr, nullptr, &nw, &nh);
        SDL_Rect ndst{293, 206, nw, nh};
        SDL_RenderCopy(m_renderer, nextTex, nullptr, &ndst);
    }
}

void App::renderShopOverlay() {
    SDL_Rect full{0, 0, kLogicalW, kLogicalH};
    auto drawDialogArrow = [&]() {
        SDL_Texture* nextTex = (m_entityAnimTick % 2 == 0) ? m_dialogNextOriginTex : m_dialogNextPressTex;
        if (nextTex) {
            int nw = 16, nh = 16;
            SDL_QueryTexture(nextTex, nullptr, nullptr, &nw, &nh);
            SDL_Rect ndst{293, 206, nw, nh};
            SDL_RenderCopy(m_renderer, nextTex, nullptr, &ndst);
        }
    };

    if (m_shopStage == ShopStage::Greeting || m_shopStage == ShopStage::Menu ||
        m_shopStage == ShopStage::TaskNotice || m_shopStage == ShopStage::Farewell) {
        if (m_shopMainTex) SDL_RenderCopy(m_renderer, m_shopMainTex, nullptr, &full);
        if (m_shopKeeperTex) {
            int kw = 162, kh = 240;
            SDL_QueryTexture(m_shopKeeperTex, nullptr, nullptr, &kw, &kh);
            SDL_Rect kdst{kLogicalW - kw, 0, kw, kh};
            SDL_RenderCopy(m_renderer, m_shopKeeperTex, nullptr, &kdst);
        }
        if (m_dialogBackTex) SDL_RenderCopy(m_renderer, m_dialogBackTex, nullptr, &full);
        m_text.drawText(m_renderer, "布鲁诺", 25, 138, 12, SDL_Color{255, 255, 255, 255}, true, 0, false);

        const SDL_Color yellow{255, 255, 0, 255};
        if (m_shopStage == ShopStage::Greeting) {
            m_text.drawText(
                m_renderer,
                "亲爱的顾客，欢迎光临本小店。本店物品齐全，请您随意挑选。我将热忱为您服务。请问你现在需要点什么?",
                12, 162, 12, yellow, true, 299, false);
            drawDialogArrow();
        } else if (m_shopStage == ShopStage::TaskNotice) {
            m_text.drawText(m_renderer, "噢，级别不够，宠物还不能接受任务！",
                            12, 162, 12, yellow, true, 299, false);
            drawDialogArrow();
        } else if (m_shopStage == ShopStage::Farewell) {
            m_text.drawText(m_renderer, "谢谢惠顾，欢迎下次再来!",
                            12, 162, 12, yellow, true, 299, false);
            drawDialogArrow();
        } else {
            const char* labels[3] = {"1.买卖", "2.任务", "3.离开"};
            const int ys[3] = {163, 184, 204};
            for (int i = 0; i < 3; ++i) {
                m_text.drawText(m_renderer, labels[i], 12, ys[i], 12, yellow, true, 0, false);
                SDL_SetRenderDrawColor(m_renderer, 255, 255, 0, 255);
                SDL_RenderDrawLine(m_renderer, 12, ys[i] + 15, 57, ys[i] + 15);
            }
        }
        return;
    }

    // Catalog / BuyConfirm / MoneyError / HelpTip base backdrop (VarietyShop)
    if (m_shopItemsTex) SDL_RenderCopy(m_renderer, m_shopItemsTex, nullptr, &full);

    static constexpr int tabXs[3] = {15, 58, 101};
    for (int t = 0; t < 3; ++t) {
        SDL_Texture* ttex = (m_shopTab == t) ? m_shopTabDownTex[static_cast<size_t>(t)]
                                             : m_shopTabUpTex[static_cast<size_t>(t)];
        if (ttex) {
            SDL_Rect td{tabXs[t], 5, 42, 20};
            SDL_RenderCopy(m_renderer, ttex, nullptr, &td);
        }
    }
    if (m_shopHelpUpTex) {
        SDL_Rect hd{263, 5, 20, 20};
        SDL_RenderCopy(m_renderer, m_shopHelpUpTex, nullptr, &hd);
    }
    if (m_shopCloseUpTex) {
        SDL_Rect cd{285, 5, 20, 20};
        SDL_RenderCopy(m_renderer, m_shopCloseUpTex, nullptr, &cd);
    }
    if (m_shopBuyUpTex) {
        SDL_Rect bd{21, 208, 62, 26};
        SDL_RenderCopy(m_renderer, m_shopBuyUpTex, nullptr, &bd);
    }
    if (m_shopSellUpTex) {
        SDL_Rect sd{238, 208, 62, 26};
        SDL_RenderCopy(m_renderer, m_shopSellUpTex, nullptr, &sd);
    }

    // Breadcrumb label at (11, 44)
    {
        static const char* kTabNames[3] = {"消耗", "装饰", "装备"};
        static const char* kSub0[4] = {"", "饮食", "清洁", "特殊"};
        static const char* kSub1[5] = {"", "饰品", "娱乐", "家具", "装修"};
        static const char* kSub2[4] = {"", "武器", "护具", "法宝"};
        std::string crumb = std::string(">> ") + kTabNames[std::clamp(m_shopTab, 0, 2)];
        if (m_shopSubTab > 0) {
            const char* subName = "";
            if (m_shopTab == 0 && m_shopSubTab <= 3) subName = kSub0[m_shopSubTab];
            else if (m_shopTab == 1 && m_shopSubTab <= 4) subName = kSub1[m_shopSubTab];
            else if (m_shopTab == 2 && m_shopSubTab <= 3) subName = kSub2[m_shopSubTab];
            if (subName[0] != '\0') crumb += std::string(" - ") + subName;
        }
        m_text.drawText(m_renderer, crumb, 11, 44, 11, SDL_Color{255, 255, 200, 255}, false, 0, false);
    }

    auto catIds = getShopCatalogIds(m_shopTab, m_shopSubTab);
    auto bagSlots = getFilteredBag(m_shopTab, m_shopSubTab);
    int maxCatRow = shopCatalogMaxRow(catIds.size());
    int maxBagRow = shopBagMaxRow(bagSlots.size());
    m_shopCatalogRow = std::clamp(m_shopCatalogRow, 0, maxCatRow);
    m_shopBagRow = std::clamp(m_shopBagRow, 0, maxBagRow);

    // Left 3-row vertical catalog list (ShoppingArea)
    for (int r = 0; r < 3; ++r) {
        size_t idx = static_cast<size_t>(m_shopCatalogRow + r);
        if (idx >= catIds.size()) break;
        int itemId = catIds[idx];
        int ry = 76 + r * 41;
        auto it = m_items.find(itemId);
        if (it != m_items.end()) {
            int iw = 32, ih = 32;
            if (SDL_Texture* iconTex = getItemIconTexture(it->second, &iw, &ih)) {
                iw = std::min(36, iw);
                ih = std::min(36, ih);
                SDL_Rect idst{12 + (40 - iw) / 2, ry + (40 - ih) / 2, iw, ih};
                SDL_RenderCopy(m_renderer, iconTex, nullptr, &idst);
            }
            m_text.drawText(m_renderer, it->second.nameUtf8, 57, ry + 4, 11,
                            SDL_Color{255, 255, 255, 255}, false, 78, false);
            m_text.drawText(m_renderer, "金币:", 57, ry + 22, 11,
                            SDL_Color{255, 255, 0, 255}, false, 0, false);
            m_text.drawText(m_renderer, std::to_string(it->second.price), 96, ry + 22, 11,
                            SDL_Color{255, 255, 0, 255}, false, 0, false);
        }
        if (!m_shopSelectIsBag && m_shopSelectedItemId == itemId && m_shopChoiceTex) {
            SDL_Rect sel{12, ry, 124, 42};
            SDL_RenderCopy(m_renderer, m_shopChoiceTex, nullptr, &sel);
        }
    }

    // Right 3x3 sellable backpack grid (DepositArea)
    for (int slot = 0; slot < 9; ++slot) {
        int r = slot / 3;
        int c = slot % 3;
        int sx = 165 + c * 41;
        int sy = 76 + r * 41;
        size_t idx = static_cast<size_t>((m_shopBagRow + r) * 3 + c);
        if (idx < bagSlots.size()) {
            const auto& bs = bagSlots[idx];
            auto it = m_items.find(bs.itemId);
            if (it != m_items.end()) {
                int iw = 32, ih = 32;
                if (SDL_Texture* iconTex = getItemIconTexture(it->second, &iw, &ih)) {
                    iw = std::min(34, iw);
                    ih = std::min(34, ih);
                    SDL_Rect idst{sx + (40 - iw) / 2, sy + (40 - ih) / 2, iw, ih};
                    SDL_RenderCopy(m_renderer, iconTex, nullptr, &idst);
                } else {
                    m_text.drawText(m_renderer, it->second.nameUtf8, sx + 2, sy + 13, 10,
                                    SDL_Color{255, 255, 255, 255}, false, 36, false);
                }
            }
            std::string qtyStr = std::to_string(bs.count);
            int qw = 0, qh = 0;
            m_text.measureText(qtyStr, 10, true, 0, qw, qh);
            m_text.drawText(m_renderer, qtyStr, sx + 38 - qw, sy + 26, 10,
                            SDL_Color{255, 255, 200, 255}, true, 0, false);
            if (m_shopSelectIsBag && m_shopSelectedItemId == bs.itemId && m_shopChoiceSaveTex) {
                SDL_Rect sel{sx, sy, 42, 42};
                SDL_RenderCopy(m_renderer, m_shopChoiceSaveTex, nullptr, &sel);
            }
        }
    }

    auto drawScrollBar = [&](int barX, int curRow, int maxRow) {
        if (m_shopScrollTrackTex) {
            SDL_Rect tsrc{0, 0, kShopScrollW, kShopScrollTrackH};
            SDL_Rect tdst{barX, kShopScrollTrackY, kShopScrollW, kShopScrollTrackH};
            SDL_RenderCopy(m_renderer, m_shopScrollTrackTex, &tsrc, &tdst);
        }
        if (m_shopScrollUpTex) {
            SDL_Rect udst{barX, kShopScrollUpY, kShopScrollW, kShopScrollArrowH};
            SDL_RenderCopy(m_renderer, m_shopScrollUpTex, nullptr, &udst);
        }
        if (m_shopScrollDownTex) {
            SDL_Rect ddst{barX, kShopScrollDownY, kShopScrollW, kShopScrollArrowH};
            SDL_RenderCopy(m_renderer, m_shopScrollDownTex, nullptr, &ddst);
        }
        if (m_shopScrollThumbTex) {
            int thumbY = shopThumbYForRow(curRow, maxRow);
            SDL_Rect thumbDst{barX, thumbY, kShopScrollW, kShopThumbH};
            SDL_RenderCopy(m_renderer, m_shopScrollThumbTex, nullptr, &thumbDst);
        }
    };
    drawScrollBar(kShopLeftScrollX, m_shopCatalogRow, maxCatRow);
    drawScrollBar(kShopRightScrollX, m_shopBagRow, maxBagRow);

    // Top Info Banner (icons/shop/information.png, 320x70 at (0,0), auto-hides after 2s)
    if (m_shopInfoTimer > 0.0 && m_shopSelectedItemId > 0) {
        if (m_shopInfoTex) {
            SDL_Rect idst{0, 0, 320, 70};
            SDL_RenderCopy(m_renderer, m_shopInfoTex, nullptr, &idst);
        }
        auto it = m_items.find(m_shopSelectedItemId);
        if (it != m_items.end()) {
            const SDL_Color yellow{255, 255, 0, 255};
            int sellPrice = std::max(1, static_cast<int>(std::floor(it->second.price * 0.4)));
            std::string row1 = it->second.nameUtf8 + "  " +
                               (m_shopSelectIsBag ? ("出售价:" + std::to_string(sellPrice))
                                                  : ("等级:" + std::to_string(it->second.levelLimit)));
            m_text.drawText(m_renderer, "名称:", 12, 8, 11, yellow, true, 0, false);
            m_text.drawText(m_renderer, row1, 52, 8, 11, yellow, false, 256, false);
            m_text.drawText(m_renderer, "描述:", 12, 28, 11, yellow, true, 0, false);
            m_text.drawText(m_renderer, it->second.bewriteUtf8, 56, 28, 11, yellow, false, 252, false);
        }
    }

    // Dropdown menu overlay (ButtonArea)
    if (m_shopDropdownTab >= 0 && m_shopDropdownTab < 3) {
        SDL_Texture* mtex = m_shopMenuTex[static_cast<size_t>(m_shopDropdownTab)];
        if (mtex) {
            int dx = (m_shopDropdownTab == 0) ? 16 : ((m_shopDropdownTab == 1) ? 60 : 102);
            int dh = (m_shopDropdownTab == 1) ? 74 : 56;
            SDL_Rect md{dx, 24, 39, dh};
            SDL_RenderCopy(m_renderer, mtex, nullptr, &md);
        }
    }

    // Gold balance right-aligned in (140, 212, 61, 20)
    {
        std::string gStr = std::to_string(m_playerGold);
        int gw = 0, gh = 0;
        m_text.measureText(gStr, 12, true, 0, gw, gh);
        m_text.drawText(m_renderer, gStr, 201 - gw, 214, 12, SDL_Color{255, 255, 0, 255}, true, 0, false);
    }

    if (m_shopStage == ShopStage::BuyConfirm) {
        auto it = m_items.find(m_shopSelectedItemId);
        bool isDecor = (it != m_items.end() && it->second.shopCategory() == 1);
        SDL_Texture* bg = (isDecor && m_shopBuyDecorTex) ? m_shopBuyDecorTex : m_shopBuyConfirmTex;
        if (bg) SDL_RenderCopy(m_renderer, bg, nullptr, &full);
        if (it != m_items.end()) {
            int iw = 34, ih = 34;
            if (SDL_Texture* iconTex = getItemIconTexture(it->second, &iw, &ih)) {
                iw = std::min(36, iw);
                ih = std::min(36, ih);
                SDL_Rect idst{166 + (40 - iw) / 2, 30 + (40 - ih) / 2, iw, ih};
                SDL_RenderCopy(m_renderer, iconTex, nullptr, &idst);
            }
            m_text.drawText(m_renderer, it->second.nameUtf8, 32, 34, 13, SDL_Color{255, 228, 84, 255}, true, 0, false);
            m_text.drawText(m_renderer, "单价: " + std::to_string(it->second.price) + " 金币",
                            32, 54, 12, SDL_Color{255, 255, 255, 255}, false, 0, false);
            m_text.drawText(m_renderer, it->second.bewriteUtf8,
                            32, 84, 12, SDL_Color{255, 255, 255, 255}, false, 256, false);
            int total = it->second.price * m_shopBuyQty;
            m_text.drawText(m_renderer,
                            "总价: " + std::to_string(total) + " 金币  (现有: " + std::to_string(m_playerGold) + ")",
                            32, 174, 12, SDL_Color{255, 228, 84, 255}, true, 0, false);
        }
        m_text.drawText(m_renderer, std::to_string(m_shopBuyQty),
                        178, 204, 13, SDL_Color{255, 255, 255, 255}, true, 0, true);
    } else if (m_shopStage == ShopStage::MoneyError) {
        if (m_shopMoneyErrorTex) SDL_RenderCopy(m_renderer, m_shopMoneyErrorTex, nullptr, &full);
    } else if (m_shopStage == ShopStage::HelpTip) {
        if (m_commHelpBackTex) SDL_RenderCopy(m_renderer, m_commHelpBackTex, nullptr, &full);
    }
}

void App::renderHospitalOverlay() {
    SDL_Rect full{0, 0, kLogicalW, kLogicalH};
    if (m_hospitalBackTex) SDL_RenderCopy(m_renderer, m_hospitalBackTex, nullptr, &full);

    if (m_hospitalStage == HospitalStage::Standing) {
        return;
    }

    if (m_dialogBackTex) SDL_RenderCopy(m_renderer, m_dialogBackTex, nullptr, &full);
    m_text.drawText(m_renderer, "艾迪娅", 22, 139, 12, SDL_Color{255, 255, 255, 255}, false, 0, false);

    auto drawDialogArrow = [&]() {
        SDL_Texture* nextTex = (m_entityAnimTick % 2 == 0) ? m_dialogNextOriginTex : m_dialogNextPressTex;
        if (nextTex) {
            int nw = 16, nh = 16;
            SDL_QueryTexture(nextTex, nullptr, nullptr, &nw, &nh);
            SDL_Rect ndst{290, 210, nw, nh};
            SDL_RenderCopy(m_renderer, nextTex, nullptr, &ndst);
        }
    };

    const auto& tierDef = getHospitalTierDef(m_hospitalTier);
    if (m_hospitalStage == HospitalStage::HealthyMsg || m_hospitalStage == HospitalStage::Diagnose) {
        m_text.drawText(m_renderer, tierDef.words, 10, 157, 12, SDL_Color{255, 255, 255, 255}, true, 280, false);
        drawDialogArrow();
    } else if (m_hospitalStage == HospitalStage::Prescribe) {
        if (m_hospitalTier >= 1 && m_hospitalTier <= 4) {
            SDL_Texture* dtex = m_drugTex[static_cast<size_t>(m_hospitalTier - 1)];
            if (dtex) {
                int dw = 32, dh = 32;
                SDL_QueryTexture(dtex, nullptr, nullptr, &dw, &dh);
                SDL_Rect ddst{26, 184, dw, dh};
                SDL_RenderCopy(m_renderer, dtex, nullptr, &ddst);
            }
        }
        const SDL_Color white{255, 255, 255, 255};
        const SDL_Color redVal{255, 0, 0, 255};
        m_text.drawText(m_renderer, "名称: ", 85, 183, 12, white, false, 0, false);
        m_text.drawText(m_renderer, tierDef.drugName, 130, 183, 12, redVal, false, 0, false);
        m_text.drawText(m_renderer, "数量: ", 85, 198, 12, white, false, 0, false);
        m_text.drawText(m_renderer, "1", 130, 198, 12, redVal, false, 0, false);
        m_text.drawText(m_renderer, "价格: ", 85, 213, 12, white, false, 0, false);
        m_text.drawText(m_renderer, std::to_string(tierDef.cost), 130, 213, 12, redVal, false, 0, false);
    } else if (m_hospitalStage == HospitalStage::ConfirmPay) {
        const SDL_Color white{255, 255, 255, 255};
        m_text.drawText(m_renderer, "1、  付款", 85, 183, 12, white, true, 0, false);
        m_text.drawText(m_renderer, "2、  取消", 85, 208, 12, white, true, 0, false);
        SDL_SetRenderDrawColor(m_renderer, 255, 255, 255, 255);
        SDL_RenderDrawLine(m_renderer, 85, 196, 145, 196);
        SDL_RenderDrawLine(m_renderer, 85, 221, 145, 221);
    } else if (m_hospitalStage == HospitalStage::HealedOk) {
        m_text.drawText(m_renderer, "您的病已经好了，以后清多注意卫生，多锻炼身体哦！",
                        10, 157, 12, SDL_Color{255, 255, 255, 255}, true, 280, false);
        drawDialogArrow();
    } else if (m_hospitalStage == HospitalStage::PayFailed) {
        m_text.drawText(m_renderer, "对不起，您的余额不足，现在无法支付药费，请确认余额。",
                        10, 157, 12, SDL_Color{255, 255, 255, 255}, true, 280, false);
        drawDialogArrow();
    }
}

void App::renderLibraryOverlay() {
    SDL_Rect full{0, 0, kLogicalW, kLogicalH};
    if (m_libCardOpen) {
        if (SDL_Texture* cardBg = getRessPicTexture("nsr", 0)) { (void)cardBg; }
        if (m_nsrPack.entryCount() > 0xB5) {
            if (SDL_Texture* bg = loadTextureFromMemory("nsr:0xB5", m_nsrPack.getEntryBytes(0xB5))) {
                SDL_RenderCopy(m_renderer, bg, nullptr, &full);
            }
        }
        std::string phon = !m_libCardWord.phoneticUtf8.empty()
                               ? m_libCardWord.phoneticUtf8
                               : m_sysDict.getPhon(m_libCardWord.word);
        std::string title = phon.empty() ? m_libCardWord.word : (m_libCardWord.word + " " + phon);
        m_text.drawText(m_renderer, title, 36, 17, 12, SDL_Color{36, 20, 10, 255}, true, 240, false);

        if (m_libCardTab == 6) {
            if (m_libCardPicTex) {
                int dw = std::min(180, m_libCardPicW);
                int dh = std::min(140, m_libCardPicH);
                SDL_Rect dst{(320 - dw) / 2, (240 - dh) / 2, dw, dh};
                SDL_RenderCopy(m_renderer, m_libCardPicTex, nullptr, &dst);
            }
        } else {
            std::string body;
            auto appendRel = [&](const std::vector<CwjlRelatedWord>& items) {
                for (const auto& item : items) {
                    std::string rw = m_dict.resolveRelatedWord(item);
                    if (rw.empty()) continue;
                    if (!body.empty()) body.push_back('\n');
                    body += rw;
                }
            };
            if (m_libCardTab == 0) body = m_libCardWord.explanationUtf8;
            else if (m_libCardTab == 1) appendRel(m_libCardWord.fanYiWords);
            else if (m_libCardTab == 2) appendRel(m_libCardWord.jinYiWords);
            else if (m_libCardTab == 3) appendRel(m_libCardWord.tongYinWords);
            else if (m_libCardTab == 4) appendRel(m_libCardWord.xingJinWords);
            else if (m_libCardTab == 5) body = m_libCardWord.exampleUtf8;
            m_text.drawText(m_renderer, body, 12, 43, 11, SDL_Color{36, 20, 10, 255}, false, 295, false);
        }

        // Dim unavailable tabs (y=211, w=37, h=20, x=12 + t*43)
        for (int t = 0; t < 7; ++t) {
            bool enabled = (t == 0) ||
                           (t == 1 && !m_libCardWord.fanYiWords.empty()) ||
                           (t == 2 && !m_libCardWord.jinYiWords.empty()) ||
                           (t == 3 && !m_libCardWord.tongYinWords.empty()) ||
                           (t == 4 && !m_libCardWord.xingJinWords.empty()) ||
                           (t == 5 && m_libCardWord.hasExample) ||
                           (t == 6 && m_libCardWord.hasPic);
            if (!enabled) {
                SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(m_renderer, 160, 160, 160, 150);
                SDL_Rect dis{12 + t * 43, 211, 37, 20};
                SDL_RenderFillRect(m_renderer, &dis);
                SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_NONE);
            }
        }
        return;
    }

    if (m_libraryBackTex) SDL_RenderCopy(m_renderer, m_libraryBackTex, nullptr, &full);

    auto drawLibBtn = [&](int idx, int x, SDL_Texture* up, SDL_Texture* down) {
        SDL_Texture* tex = (m_libPressedBtn == idx && down) ? down : up;
        if (tex) {
            SDL_Rect r{x, 13, 25, 25};
            SDL_RenderCopy(m_renderer, tex, nullptr, &r);
        }
    };
    drawLibBtn(0, 217, m_libSearchUpTex, m_libSearchDownTex);
    drawLibBtn(1, 252, m_libHelpUpTex, m_libHelpDownTex);
    drawLibBtn(2, 283, m_libCloseUpTex, m_libCloseDownTex);

    // Search input (15, 14, 200, 30)
    if (!m_libSearchText.empty()) {
        SDL_Rect clip{16, 15, 198, 28};
        SDL_RenderSetClipRect(m_renderer, &clip);
        m_text.drawText(m_renderer, m_libSearchText, 19, 22, 12, SDL_Color{40, 24, 12, 255}, false, 0, false);
        SDL_RenderSetClipRect(m_renderer, nullptr);
    }

    // 8 visible A-Z rows inside (14, 51, 273, 167), lineHeight = 20
    const int total = static_cast<int>(m_dict.azIndexTable().size());
    const int maxS = std::max(0, total - 8);
    m_libScroll = std::clamp(m_libScroll, 0, maxS);
    const SDL_Color listOrange{207, 93, 0, 255};
    const SDL_Color white{255, 255, 255, 255};
    for (int r = 0; r < 8; ++r) {
        int idx = m_libScroll + r;
        if (idx >= total) break;
        int ry = 52 + r * 20;
        bool sel = (idx == m_libFocusIdx);
        if (sel) {
            SDL_SetRenderDrawColor(m_renderer, listOrange.r, listOrange.g, listOrange.b, 255);
            SDL_Rect hi{15, ry, 271, 20};
            SDL_RenderFillRect(m_renderer, &hi);
        }
        uint32_t wid = m_dict.getAZWordId(static_cast<size_t>(idx));
        std::string w = m_dict.readMainWord(wid);
        std::string ln = m_dict.getLessonNameByWordId(wid);
        std::string label = ln.empty() ? w : (w + ": " + ln);
        SDL_Rect rowClip{15, ry, 270, 20};
        SDL_RenderSetClipRect(m_renderer, &rowClip);
        m_text.drawText(m_renderer, label, 19, ry + 4, 12, sel ? white : listOrange, false, 0, false);
        SDL_RenderSetClipRect(m_renderer, nullptr);
    }

    if (m_libSliderTex) {
        int sy = 71 + ((maxS > 0) ? (m_libScroll * 105) / maxS : 0);
        SDL_Rect sr{287, sy, 20, 24};
        SDL_RenderCopy(m_renderer, m_libSliderTex, nullptr, &sr);
    }

    if (m_libSoftKeyOpen) {
        SDL_SetRenderDrawColor(m_renderer, 245, 232, 205, 255);
        SDL_Rect kb{0, 148, 320, 92};
        SDL_RenderFillRect(m_renderer, &kb);
        SDL_SetRenderDrawColor(m_renderer, 160, 100, 40, 255);
        SDL_RenderDrawLine(m_renderer, 0, 148, 320, 148);
        static const char* kRows[3] = {"ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ"};
        for (int r = 0; r < 3; ++r) {
            const char* row = kRows[r];
            for (int c = 0; row[c] != '\0'; ++c) {
                int bx = 10 + c * 30;
                int by = 152 + r * 22;
                SDL_SetRenderDrawColor(m_renderer, 255, 248, 232, 255);
                SDL_Rect keyR{bx, by, 28, 20};
                SDL_RenderFillRect(m_renderer, &keyR);
                SDL_SetRenderDrawColor(m_renderer, 180, 120, 60, 255);
                SDL_RenderDrawRect(m_renderer, &keyR);
                std::string s(1, row[c]);
                m_text.drawText(m_renderer, s, bx + 14, by + 4, 11, SDL_Color{40, 24, 12, 255}, true, 0, true);
            }
        }
        auto drawActKey = [&](int x, int w, const char* lbl) {
            SDL_SetRenderDrawColor(m_renderer, 235, 210, 170, 255);
            SDL_Rect r{x, 196, w, 20};
            SDL_RenderFillRect(m_renderer, &r);
            SDL_SetRenderDrawColor(m_renderer, 180, 120, 60, 255);
            SDL_RenderDrawRect(m_renderer, &r);
            m_text.drawText(m_renderer, lbl, x + w / 2, 200, 10, SDL_Color{40, 24, 12, 255}, true, 0, true);
        };
        drawActKey(190, 36, "Space");
        drawActKey(228, 28, "Del");
        drawActKey(258, 26, "Clr");
        drawActKey(286, 26, "OK");
    }
}

void App::renderSelectLibOverlay() {
    SDL_Rect full{0, 0, kLogicalW, kLogicalH};
    if (m_nsrPack.entryCount() > 0x9F) {
        if (SDL_Texture* bg = loadTextureFromMemory("nsr:0x9F", m_nsrPack.getEntryBytes(0x9F))) {
            SDL_RenderCopy(m_renderer, bg, nullptr, &full);
        }
    }
    const int n = static_cast<int>(m_libCandidates.size());
    const int maxS = std::max(0, n - 5);
    m_selectLibScroll = std::clamp(m_selectLibScroll, 0, maxS);
    const SDL_Color listOrange{207, 93, 0, 255};
    const SDL_Color white{255, 255, 255, 255};
    for (int r = 0; r < 5; ++r) {
        int idx = m_selectLibScroll + r;
        if (idx >= n) break;
        int ry = 92 + r * 18;
        bool sel = (idx == m_selectLibIdx);
        if (sel) {
            SDL_SetRenderDrawColor(m_renderer, listOrange.r, listOrange.g, listOrange.b, 255);
            SDL_Rect hi{32, ry, 239, 18};
            SDL_RenderFillRect(m_renderer, &hi);
        }
        SDL_Rect clip{32, ry, 237, 18};
        SDL_RenderSetClipRect(m_renderer, &clip);
        m_text.drawText(m_renderer, m_libCandidates[static_cast<size_t>(idx)].rootNameUtf8,
                        35, ry + 3, 12, sel ? white : listOrange, false, 0, false);
        SDL_RenderSetClipRect(m_renderer, nullptr);
    }
    if (m_nsrPack.entryCount() > 0x10) {
        if (SDL_Texture* slider = loadTextureFromMemory("nsr:0x10", m_nsrPack.getEntryBytes(0x10))) {
            int span = std::max(1, 165 - 111 - 24);
            int sy = 111 + ((maxS > 0) ? (m_selectLibScroll * span) / maxS : 0);
            SDL_Rect sr{272, sy, 20, 24};
            SDL_RenderCopy(m_renderer, slider, nullptr, &sr);
        }
    }
}

void App::renderSystemSetOverlay() {
    SDL_Rect full{0, 0, kLogicalW, kLogicalH};
    if (m_syssetBackTex) SDL_RenderCopy(m_renderer, m_syssetBackTex, nullptr, &full);
    SDL_Texture* st = m_muted ? m_syssetSoundOffTex : m_syssetSoundOnTex;
    if (st) {
        SDL_Rect r{175, 72, 40, 25};
        SDL_RenderCopy(m_renderer, st, nullptr, &r);
    }
    if (m_sysSetNoDemoMsgOpen) {
        if (m_tipBlankTex) SDL_RenderCopy(m_renderer, m_tipBlankTex, nullptr, &full);
        m_text.drawText(m_renderer, "没有视频文件!", 110, 120, 12,
                        SDL_Color{255, 255, 255, 255}, true, 0, false);
        SDL_Texture* ctex = m_sysSetNoDemoClosePressed ? m_tipClosePressTex : m_tipCloseOriginTex;
        if (ctex) {
            SDL_Rect cdst{229, 79, 20, 20};
            SDL_RenderCopy(m_renderer, ctex, nullptr, &cdst);
        }
    }
}

void App::renderHudOverlay() {
    if (m_hudOverlay == HudOverlay::QuickStatusTip) {
        if (!m_statusPadTex) return;
        int padW = 109, padH = 111;
        SDL_QueryTexture(m_statusPadTex, nullptr, nullptr, &padW, &padH);
        int px = (kLogicalW - padW < m_statusTipAnchorX) ? (m_statusTipAnchorX - padW) : m_statusTipAnchorX;
        int py = (padH <= m_statusTipAnchorY) ? (m_statusTipAnchorY - padH) : m_statusTipAnchorY;
        px = std::clamp(px, 0, kLogicalW - padW);
        py = std::clamp(py, 0, kLogicalH - padH);
        SDL_Rect padDst{px, py, padW, padH};
        SDL_RenderCopy(m_renderer, m_statusPadTex, nullptr, &padDst);

        const int barYs[5] = {19, 37, 55, 73, 91};
        const int barVals[5] = {m_petHunger, m_petEnergy, m_petDear, m_petCleanness, m_petHealth};
        const int barMaxs[5] = {m_petMaxHunger, m_petMaxEnergy, m_petMaxDear, m_petMaxCleanness, m_petMaxHealth};
        for (int i = 0; i < 5; ++i) {
            renderStatusBar(px + 39, py + barYs[i], barVals[i], barMaxs[i]);
        }
        return;
    }

    if (m_hudOverlay == HudOverlay::HomeDialog) {
        std::string cutRel = "icons/portrait/pet" + std::to_string(std::clamp(m_petSpecies, 1, 3)) +
                             "_level_" + std::to_string(petPortraitStage()) + "_cut.png";
        int pw = 0, ph = 0;
        if (SDL_Texture* cutTex = loadTextureFile(cutRel, &pw, &ph)) {
            SDL_Rect pdst{0, 0, pw, ph};
            SDL_RenderCopy(m_renderer, cutTex, nullptr, &pdst);
        }
        if (m_dialogBackTex) {
            SDL_Rect full{0, 0, kLogicalW, kLogicalH};
            SDL_RenderCopy(m_renderer, m_dialogBackTex, nullptr, &full);
        }
        m_text.drawText(m_renderer, m_petNameUtf8, 22, 139, 12,
                        SDL_Color{255, 255, 255, 255}, false, 0, false);
        m_text.drawText(m_renderer, m_homeDialogTextUtf8, 52, 162, 12,
                        SDL_Color{255, 255, 255, 255}, true, 254, false);

        auto drawDialogTextBtn = [&](const char* label, int bx, int by) {
            m_text.drawText(m_renderer, label, bx, by + 3, 12,
                            SDL_Color{255, 255, 255, 255}, true, 0, false);
            SDL_SetRenderDrawColor(m_renderer, 255, 255, 255, 255);
            SDL_RenderDrawLine(m_renderer, bx, by + 18, bx + 35, by + 18);
        };
        drawDialogTextBtn("\xE7\xA1\xAE\xE5\xAE\x9A", 10, 157);
        if (m_homeDialogType != 0) {
            drawDialogTextBtn("\xE5\xBF\xBD\xE7\x95\xA5", 10, 180);
        }
        return;
    }

    if (m_hudOverlay == HudOverlay::PetStatus) {
        SDL_Rect full{0, 0, kLogicalW, kLogicalH};
        if (m_petStatusBackTex) SDL_RenderCopy(m_renderer, m_petStatusBackTex, nullptr, &full);

        std::string cutRel = "icons/portrait/pet" + std::to_string(std::clamp(m_petSpecies, 1, 3)) +
                             "_level_" + std::to_string(petPortraitStage()) + "_cut.png";
        int cw = 0, ch = 0;
        if (SDL_Texture* cutTex = loadTextureFile(cutRel, &cw, &ch)) {
            SDL_Rect cdst{0, 0, cw, ch};
            SDL_RenderCopy(m_renderer, cutTex, nullptr, &cdst);
        }

        const SDL_Color white{255, 255, 255, 255};
        m_text.drawText(m_renderer, std::to_string(m_petPotential), 190, 13, 12, white, false, 0, false);
        m_text.drawText(m_renderer, std::to_string(m_playerGold), 180, 187, 12, white, false, 0, false);

        SDL_Texture* pageTex = m_petStatusPageTex[static_cast<size_t>(std::clamp(m_statusPage - 1, 0, 2))];
        if (pageTex) {
            int pw = 164, ph = 150;
            SDL_QueryTexture(pageTex, nullptr, nullptr, &pw, &ph);
            SDL_Rect pageDst{156, 30, pw, ph};
            SDL_RenderCopy(m_renderer, pageTex, nullptr, &pageDst);
        }

        auto drawBtn = [&](const std::string& rel, int x, int y, int w, int h) {
            if (SDL_Texture* t = loadTextureFile(rel)) {
                SDL_Rect r{x, y, w, h};
                SDL_RenderCopy(m_renderer, t, nullptr, &r);
            }
        };

        if (m_statusPage == 1) {
            int64_t ageHours = 0;
            if (m_petBirth[0] >= 2000) {
                std::tm lt{};
                lt.tm_year = m_petBirth[0] - 1900;
                lt.tm_mon = std::clamp(m_petBirth[1] - 1, 0, 11);
                lt.tm_mday = std::clamp(m_petBirth[2], 1, 31);
                lt.tm_hour = std::clamp(m_petBirth[3], 0, 23);
                lt.tm_min = std::clamp(m_petBirth[4], 0, 59);
                lt.tm_sec = std::clamp(m_petBirth[5], 0, 59);
                lt.tm_isdst = -1;
                std::time_t bt = std::mktime(&lt);
                std::time_t nt = std::time(nullptr);
                if (bt > 0 && nt >= bt) {
                    ageHours = static_cast<int64_t>(nt - bt) / 3600;
                }
            }
            std::string bday = std::to_string(m_petBirth[0]) + "-" +
                               std::to_string(m_petBirth[1]) + "-" +
                               std::to_string(m_petBirth[2]);
            m_text.drawText(m_renderer, m_petNameUtf8, 200, 44, 12, white, false, 0, false);
            m_text.drawText(m_renderer, std::to_string(ageHours) + "\xE5\xB0\x8F\xE6\x97\xB6", 200, 70, 12, white, false, 0, false);
            m_text.drawText(m_renderer, bday, 200, 94, 12, white, false, 0, false);
            m_text.drawText(m_renderer, std::to_string(m_petLevel), 200, 119, 12, white, false, 0, false);
            m_text.drawText(m_renderer, std::to_string(m_petExp), 200, 144, 12, white, false, 0, false);
        } else if (m_statusPage == 2) {
            m_text.drawText(m_renderer, std::to_string(m_petHunger) + "/" + std::to_string(m_petMaxHunger), 200, 45, 12, white, false, 0, false);
            m_text.drawText(m_renderer, std::to_string(m_petCleanness) + "/" + std::to_string(m_petMaxCleanness), 200, 68, 12, white, false, 0, false);
            m_text.drawText(m_renderer, std::to_string(m_petMood) + "/" + std::to_string(m_petMaxMood), 200, 91, 12, white, false, 0, false);
            m_text.drawText(m_renderer, std::to_string(m_petHealth) + "/" + std::to_string(m_petMaxHealth), 200, 113, 12, white, false, 0, false);
            m_text.drawText(m_renderer, std::to_string(m_petDear) + "/" + std::to_string(m_petMaxDear), 200, 137, 12, white, false, 0, false);
            m_text.drawText(m_renderer, std::to_string(m_petEnergy) + "/" + std::to_string(m_petMaxEnergy), 200, 160, 12, white, false, 0, false);
        } else {
            m_text.drawText(m_renderer, std::to_string(m_petStrength), 200, 53, 12, white, false, 0, false);
            m_text.drawText(m_renderer, std::to_string(m_petWisdom), 200, 87, 12, white, false, 0, false);
            m_text.drawText(m_renderer, std::to_string(m_petAgility), 200, 120, 12, white, false, 0, false);

            bool canAdd = (m_petPotential > 0);
            const int plusYs[3] = {50, 82, 113};
            for (int i = 0; i < 3; ++i) {
                const char* tex = !canAdd ? "icons/btn_disable_potential_add.png"
                                          : (m_statusPressedBtn == i ? "icons/btn_press_potential_add.png"
                                                                     : "icons/btn_origin_potential_add.png");
                drawBtn(tex, 282, plusYs[i], 20, 20);
            }
            const char* autoTex = !canAdd ? "icons/btn_disable_auto_distribute.png"
                                          : (m_statusPressedBtn == 3 ? "icons/btn_press_auto_distribute.png"
                                                                     : "icons/btn_origin_auto_distribute.png");
            drawBtn(autoTex, 172, 148, 124, 27);
        }

        drawBtn("icons/public/btn_origin_help.png", 263, 5, 20, 20);
        drawBtn("icons/public/btn_origin_close.png", 285, 5, 20, 20);
        drawBtn(m_statusPage <= 1 ? "icons/btn_disable_petStatus_left_arrow.png"
                                  : "icons/btn_origin_petStatus_left_arrow.png",
                255, 180, 20, 20);
        drawBtn(m_statusPage >= 3 ? "icons/btn_disable_petStatus_right_arrow.png"
                                  : "icons/btn_origin_petStatus_right_arrow.png",
                282, 180, 20, 20);
        drawBtn("icons/btn_origin_petStatus_articles.png", 165, 208, 62, 26);
        drawBtn("icons/btn_origin_petStatus_shape.png", 238, 208, 62, 26);

        if (m_statusShapeOpen) {
            drawBtn("icons/pet_status_shape_back.png", 0, 0, kLogicalW, kLogicalH);
            int maxStage = petPortraitStage();
            int showIdx = std::clamp(m_statusShapeIdx, 1, maxStage);
            std::string shapeRel = "icons/portrait/pet" + std::to_string(std::clamp(m_petSpecies, 1, 3)) +
                                   "_level_" + std::to_string(showIdx) + ".png";
            int sw = 0, sh = 0;
            if (SDL_Texture* stex = loadTextureFile(shapeRel, &sw, &sh)) {
                SDL_Rect sdst{(kLogicalW - sw) / 2, (kLogicalH - sh) / 2, sw, sh};
                SDL_RenderCopy(m_renderer, stex, nullptr, &sdst);
            }
            drawBtn(m_statusShapePressedBtn == 0 ? "icons/public/btn_press_close.png"
                                                 : "icons/public/btn_origin_close.png",
                    230, 61, 20, 20);
            const char* leftArrow = (showIdx <= 1) ? "icons/btn_disable_pet_shape_left_arrow.png"
                                                   : (m_statusShapePressedBtn == 1 ? "icons/btn_press_pet_shape_left_arrow.png"
                                                                                   : "icons/btn_origin_pet_shape_left_arrow.png");
            drawBtn(leftArrow, 47, 104, 17, 33);
            const char* rightArrow = (showIdx >= maxStage) ? "icons/btn_disable_pet_shape_right_arrow.png"
                                                           : (m_statusShapePressedBtn == 2 ? "icons/btn_press_pet_shape_right_arrow.png"
                                                                                           : "icons/btn_origin_pet_shape_right_arrow.png");
            drawBtn(rightArrow, 257, 104, 17, 33);
        }
        return;
    }

    if (m_hudOverlay == HudOverlay::Backpack) {
        renderBackpackOverlay();
        return;
    }

    if (m_hudOverlay == HudOverlay::TaskList) {
        renderTaskListOverlay();
        return;
    }

    if (m_hudOverlay == HudOverlay::Help) {
        SDL_Rect full{0, 0, kLogicalW, kLogicalH};
        if (m_commHelpBackTex) SDL_RenderCopy(m_renderer, m_commHelpBackTex, nullptr, &full);
        return;
    }

    if (m_hudOverlay == HudOverlay::SystemSet) {
        SDL_Rect full{0, 0, kLogicalW, kLogicalH};
        if (m_syssetBackTex) SDL_RenderCopy(m_renderer, m_syssetBackTex, nullptr, &full);
        SDL_Texture* st = m_muted ? m_syssetSoundOffTex : m_syssetSoundOnTex;
        if (st) {
            SDL_Rect r{175, 72, 40, 25};
            SDL_RenderCopy(m_renderer, st, nullptr, &r);
        }
        return;
    }

    if (m_hudOverlay == HudOverlay::MiniGame) {
        m_miniGames.render();
        return;
    }

    if (m_hudOverlay == HudOverlay::NpcDialog) {
        renderNpcDialogOverlay();
        return;
    }

    if (m_hudOverlay == HudOverlay::ShopPreview) {
        renderShopOverlay();
        return;
    }

    if (m_hudOverlay == HudOverlay::HospitalPreview) {
        renderHospitalOverlay();
        return;
    }

    if (m_hudOverlay == HudOverlay::LibraryPreview) {
        renderLibraryOverlay();
        return;
    }

    if (m_hudOverlay == HudOverlay::BattlePreview) {
        renderEncounterOverlay();
    }
}

void App::render() {
    SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, 255);
    SDL_RenderClear(m_renderer);

    switch (m_scene) {
        case SceneKind::StartMenu:
            renderStartMenu();
            break;
        case SceneKind::VideoPlayer:
            renderVideoPlayer();
            break;
        case SceneKind::HelpViewer:
            renderHelpViewer();
            break;
        case SceneKind::CreateTip:
            renderCreateTip();
            break;
        case SceneKind::CreateSelf:
            renderCreateSelf();
            break;
        case SceneKind::CreateRecommend:
            renderCreateRecommend();
            break;
        case SceneKind::PropertyList:
            renderPropertyList();
            break;
        case SceneKind::NwfViewer:
            renderNwfViewer();
            break;
        case SceneKind::HomeRoom:
            renderHomeRoom();
            break;
        case SceneKind::MapView:
            renderMapView();
            break;
    }

    if ((m_scene == SceneKind::HomeRoom || m_scene == SceneKind::MapView) &&
        m_upgradeModal != UpgradeModal::None) {
        SDL_Rect full{0, 0, kLogicalW, kLogicalH};
        if (m_upgradeModal == UpgradeModal::Congratulation) {
            int frameIdx = std::clamp(m_upgradeFrame, 0, 45);
            int picId = std::clamp(m_petSpecies, 1, 3) * 0x114 +
                        petPortraitStage() * 0x2e + frameIdx - 0x142;
            if (picId >= 0 && static_cast<uint32_t>(picId) < m_upgradePack.entryCount()) {
                SDL_Texture* utex = loadTextureFromMemory(
                    "upgrade_pic:" + std::to_string(picId),
                    m_upgradePack.getEntryBytes(static_cast<uint32_t>(picId)));
                if (utex) {
                    SDL_RenderCopy(m_renderer, utex, nullptr, &full);
                }
            }
        } else {
            const char* tipPath = (m_upgradeModal == UpgradeModal::PotentialOkTip)
                                      ? "icons/potential_ok_tip.png"
                                      : "icons/experience_ok_tip.png";
            if (SDL_Texture* ttex = loadTextureFile(tipPath)) {
                SDL_RenderCopy(m_renderer, ttex, nullptr, &full);
            }
            const char* quitPath = m_upgradeTipQuitPressed
                                       ? "icons/btn_press_tip_quit.png"
                                       : "icons/btn_origin_tip_quit.png";
            if (SDL_Texture* qtex = loadTextureFile(quitPath)) {
                SDL_Rect qdst{242, 58, 21, 21};
                SDL_RenderCopy(m_renderer, qtex, nullptr, &qdst);
            }
        }
    }

    if (m_selectLibOpen) {
        renderSelectLibOverlay();
    }
    if (m_sysSetOpen) {
        renderSystemSetOverlay();
    }
    if (m_helpPopup.isOpen()) {
        m_helpPopup.render(m_renderer, &m_text, m_commHelpBackTex, m_commHelpSliderTex);
    }

    SDL_RenderPresent(m_renderer);
}

void App::loadFightFrameCounts() {
    m_fightFrameCounts.clear();
    std::ifstream in(fsFromUtf8(assetPePath("icons/fight/frame_info.txt")), std::ios::binary);
    if (!in.is_open()) return;
    std::string line;
    std::string curSec;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ' || line.back() == '\t')) {
            line.pop_back();
        }
        size_t b = 0;
        while (b < line.size() && (line[b] == ' ' || line[b] == '\t')) ++b;
        line = line.substr(b);
        if (line.empty() || (line.size() >= 2 && line[0] == '/' && line[1] == '/')) continue;
        if (line.front() == '[' && line.back() == ']') {
            curSec = line;
        } else if (!curSec.empty()) {
            m_fightFrameCounts[curSec] = std::max(1, std::atoi(line.c_str()));
            curSec.clear();
        }
    }
}

void App::applyMapRunData() {
    std::string path = saveDir() + "/petrundata.ini";
    IniFile ini;
    if (!ini.load(path)) return;
    int count = ini.getInt("system", "count", 0);
    for (int i = 0; i < count; ++i) {
        std::string sec = "Item" + std::to_string(i);
        if (!ini.hasSection(sec)) continue;
        int mapId = ini.getInt(sec, "MapID", 0);
        if (mapId != m_currentMapId) continue;
        int mapItemId = ini.getInt(sec, "MapItemID", -1);
        int en = ini.getInt(sec, "Enable", 0);
        int vis = ini.getInt(sec, "Visible", 0);
        for (auto& ev : m_mapEvents) {
            if (ev.mapItemId == mapItemId) {
                ev.enable = en;
                ev.visible = vis;
            }
        }
        for (auto& mon : m_mapMonsters) {
            if (mon.mapItemId == mapItemId) {
                mon.enable = en;
                mon.visible = (vis != 0);
            }
        }
    }
}

void App::saveMapRunData(int mapId, int mapItemId, int enable, int visible) {
    if (m_opts.smokeTest) return;
    std::filesystem::create_directories(fsFromUtf8(saveDir()));
    std::string path = saveDir() + "/petrundata.ini";
    struct Entry { int mapId; int mapItemId; int enable; int visible; };
    std::vector<Entry> entries;
    IniFile ini;
    if (ini.load(path)) {
        int count = ini.getInt("system", "count", 0);
        for (int i = 0; i < count; ++i) {
            std::string sec = "Item" + std::to_string(i);
            if (!ini.hasSection(sec)) continue;
            entries.push_back({
                ini.getInt(sec, "MapID", 0),
                ini.getInt(sec, "MapItemID", 0),
                ini.getInt(sec, "Enable", 0),
                ini.getInt(sec, "Visible", 0)
            });
        }
    }
    bool updated = false;
    for (auto& e : entries) {
        if (e.mapId == mapId && e.mapItemId == mapItemId) {
            e.enable = enable;
            e.visible = visible;
            updated = true;
            break;
        }
    }
    if (!updated) {
        entries.push_back({mapId, mapItemId, enable, visible});
    }
    std::ofstream out(fsFromUtf8(path), std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return;
    out << "[system]\ncount=" << entries.size() << "\n";
    for (size_t i = 0; i < entries.size(); ++i) {
        out << "[Item" << i << "]\n"
            << "MapID=" << entries[i].mapId << "\n"
            << "MapItemID=" << entries[i].mapItemId << "\n"
            << "Enable=" << entries[i].enable << "\n"
            << "Visible=" << entries[i].visible << "\n";
    }
}

void App::setEncounterDialogText(const std::string& utf8) {
    m_encDialogLines.clear();
    m_encDialogPageStart = 0;
    if (utf8.empty()) return;

    auto nextCharLen = [](const std::string& s, size_t idx) -> size_t {
        unsigned char c = static_cast<unsigned char>(s[idx]);
        if ((c & 0x80) == 0) return 1;
        if ((c & 0xE0) == 0xC0) return std::min<size_t>(2, s.size() - idx);
        if ((c & 0xF0) == 0xE0) return std::min<size_t>(3, s.size() - idx);
        if ((c & 0xF8) == 0xF0) return std::min<size_t>(4, s.size() - idx);
        return 1;
    };

    std::string cur;
    size_t i = 0;
    while (i < utf8.size()) {
        if (utf8[i] == '\r') { ++i; continue; }
        if (utf8[i] == '\n') {
            m_encDialogLines.push_back(cur);
            cur.clear();
            ++i;
            continue;
        }
        size_t clen = nextCharLen(utf8, i);
        std::string ch = utf8.substr(i, clen);
        std::string candidate = cur + ch;
        int w = 0, h = 0;
        m_text.measureText(candidate, 12, true, 0, w, h);
        if (!cur.empty() && w > 280) {
            m_encDialogLines.push_back(cur);
            cur = ch;
        } else {
            cur = std::move(candidate);
        }
        i += clen;
    }
    if (!cur.empty()) m_encDialogLines.push_back(cur);
}

void App::showEncounterTip(const std::vector<std::string>& lines, int x, int y, EncTipAction action) {
    m_encTipOpen = true;
    m_encTipClosePressed = false;
    m_encTipLines = lines;
    m_encTipX = x;
    m_encTipY = y;
    m_encTipAction = action;
}

void App::applyEncounterCost() {
    m_petHunger = std::clamp(
        static_cast<int>(std::floor(static_cast<double>(m_petHunger) - static_cast<double>(m_petHunger) * 0.01)),
        0, m_petMaxHunger);
    m_petCleanness = std::clamp(m_petCleanness - 1, 0, m_petMaxCleanness);
}

int App::applyEnergyPercentLoss(double pct) {
    int before = m_petEnergy;
    int next = static_cast<int>(std::floor(static_cast<double>(m_petEnergy) + static_cast<double>(m_petMaxEnergy) * pct));
    m_petEnergy = std::clamp(next, 0, m_petMaxEnergy);
    return std::max(0, before - m_petEnergy);
}

void App::triggerMapEvent(int eventIdx) {
    if (eventIdx < 0 || static_cast<size_t>(eventIdx) >= m_mapEvents.size()) return;
    m_savedWalkPath = m_walkPath;
    m_savedStepTargetX = m_stepTargetTileX;
    m_savedStepTargetY = m_stepTargetTileY;
    m_savedWasWalking = m_isWalking;
    m_savedPendingAction = m_pendingAction;
    stopWalking(true);

    m_activeMapEventIdx = eventIdx;
    const auto& ev = m_mapEvents[static_cast<size_t>(eventIdx)];
    std::string msg;
    if (ev.itemType == 4) {
        auto it = m_events.find(ev.itemId);
        if (it != m_events.end()) msg = it->second.wordsUtf8;
    } else if (ev.itemType == 6) {
        auto it = m_events.find(ev.eventId);
        if (it != m_events.end()) msg = it->second.nameUtf8;
    }
    if (msg.empty()) msg = "...";
    setEncounterDialogText(msg);
    m_encTipOpen = false;
    m_encStage = EncounterStage::MapEventMsg;
    m_hudOverlay = HudOverlay::BattlePreview;
}

void App::triggerMonsterEncounter(int monsterIdx) {
    if (monsterIdx < 0 || static_cast<size_t>(monsterIdx) >= m_mapMonsters.size()) return;
    const auto& mon = m_mapMonsters[static_cast<size_t>(monsterIdx)];
    auto mit = m_monsters.find(mon.monsterId);
    if (mit == m_monsters.end()) return;
    const MonsterDef& def = mit->second;

    m_activeMonsterIdx = monsterIdx;
    m_encData = EncounterData{};
    m_encData.level = std::max(1, mon.level);
    m_encData.monsterId = def.id;
    m_encData.nameUtf8 = def.nameUtf8;
    m_encData.charm = std::max(1, m_encData.level * def.charmMul + def.charmAdd);
    m_encData.strong = std::max(1, m_encData.level * def.strongMul + def.strongAdd);
    m_encData.brains = std::max(1, m_encData.level * def.brainsMul + def.brainsAdd);
    m_encData.experience = m_encData.level * def.expMul + def.expAdd;
    m_encData.thew = std::max(1, m_encData.level * def.thewMul + def.thewAdd);
    m_encData.iconId = def.iconId;
    m_encData.headPng = def.headPng;
    m_encData.monsterWordsUtf8 = def.wordsUtf8;
    m_encData.actionIds = def.actionIds;
    m_encData.selecAAR = mon.selecAAR;
    m_encData.canRunaway = (mon.selecAAR & 1) != 0;
    m_encData.mapItemId = mon.mapItemId;
    m_encData.soundMonsterIdx = (std::rand() % 10) + 1;

    if (def.afterWarEvent != 0) {
        auto eit = m_events.find(def.afterWarEvent);
        if (eit != m_events.end()) {
            const auto& ev = eit->second;
            m_encData.afterWarMoney = ev.minMoney + (ev.minMoney > 0 ? (std::rand() % ev.minMoney) : 0);
            int r = std::rand() % 1000;
            int acc = 0;
            for (const auto& [lid, lrd] : ev.drops) {
                if (r < acc || acc + lrd < r) {
                    acc += lrd;
                } else {
                    m_encData.afterWarDropItemId = lid;
                    break;
                }
            }
        }
    }
    if (def.afterAnswerEvent != 0) {
        auto eit = m_events.find(def.afterAnswerEvent);
        if (eit != m_events.end()) {
            m_encData.afterAnswerRewards = eit->second.rewards;
            m_encData.afterAnswerCount = eit->second.count;
            m_encData.afterAnswerWordsUtf8 = eit->second.wordsUtf8;
        }
    }
    if (def.fallWarEvent != 0) {
        auto eit = m_events.find(def.fallWarEvent);
        if (eit != m_events.end()) {
            m_encData.fallWarRewards = eit->second.rewards;
            m_encData.fallWarCount = eit->second.count;
            m_encData.fallWarWordsUtf8 = eit->second.wordsUtf8;
        }
    }

    m_encMonsterPreviewTex = nullptr;
    if (!m_encData.actionIds.empty()) {
        m_encMonsterPreviewTex = loadTextureFile("icons/" + std::to_string(m_encData.actionIds[0]) + ".png");
    } else if (!mon.battleFrames.empty()) {
        m_encMonsterPreviewTex = mon.battleFrames[0];
    } else if (!mon.frames.empty()) {
        m_encMonsterPreviewTex = mon.frames[0];
    }

    m_encTipOpen = false;
    m_encResultSummaryUtf8.clear();
    setEncounterDialogText(m_encData.monsterWordsUtf8);
    m_encStage = EncounterStage::SelectIntro;
    m_hudOverlay = HudOverlay::BattlePreview;
}

void App::startEncounterAnswer() {
    m_encData.selecAAR = 4;
    if (m_fightQuestions.empty()) {
        enterEncounterPrize();
        return;
    }
    size_t idx = static_cast<size_t>(std::rand()) % m_fightQuestions.size();
    m_encQuestion = m_fightQuestions[idx];
    setEncounterDialogText(m_encQuestion.questionUtf8);
    m_encStage = EncounterStage::AnswerIntro;
}

void App::startEncounterFight() {
    m_encData.selecAAR = 2;
    m_fight = FightState{};
    m_fight.petMaxHp = std::max(1, m_petMaxEnergy);
    m_fight.petHp = m_fight.petMaxHp;
    m_fight.monMaxHp = std::max(1, m_encData.thew);
    m_fight.monHp = m_fight.monMaxHp;
    m_fight.petAtbMax = 100;
    m_fight.monAtbMax = 100;

    const int monStrong = std::max(1, m_encData.strong);
    const int monBrains = std::max(1, m_encData.brains);
    const int monCharm = std::max(1, m_encData.charm);
    const int petForce = std::max(1, m_petStrength);
    const int petInt = std::max(1, m_petWisdom);
    const int petCharm = std::max(1, m_petAgility);

    if (petCharm < monCharm) {
        m_fight.petAtbSpeed = 10;
        m_fight.monAtbSpeed = ((monCharm - petCharm) * 10) / monCharm + 10;
    } else {
        m_fight.monAtbSpeed = 10;
        m_fight.petAtbSpeed = ((petCharm - monCharm) * 10) / petCharm + 10;
    }

    m_fight.monDmgToPet = std::max(1, ((monStrong * monStrong * 10) / petForce) / petCharm);
    m_fight.petPhysDmg = std::max(1, ((petForce * petForce * 10) / monStrong) / monCharm);
    m_fight.petMagicDmg = std::max(1, static_cast<int>(
        std::floor((((static_cast<double>(petInt) * petInt) * 13.5) / monBrains) / monCharm)));

    m_fight.petStage = std::clamp((m_petLevel - 1) / 5 + 1, 1, 6);
    std::string physKey = "[pet" + std::to_string(m_petSpecies) + "_level_" + std::to_string(m_fight.petStage) + "_physical]";
    std::string magicKey = "[pet" + std::to_string(m_petSpecies) + "_level_" + std::to_string(m_fight.petStage) + "_magic]";
    int physCnt = m_fightFrameCounts.count(physKey) ? m_fightFrameCounts[physKey] : 4;
    int magicCnt = m_fightFrameCounts.count(magicKey) ? m_fightFrameCounts[magicKey] : 4;

    for (int i = 1; i <= physCnt; ++i) {
        if (SDL_Texture* t = loadTextureFile("icons/fight/pet" + std::to_string(m_petSpecies) + "-" +
                                             std::to_string(m_fight.petStage) + "-1-" + std::to_string(i) + ".png")) {
            m_fight.petPhysFrames.push_back(t);
        }
    }
    for (int i = 1; i <= magicCnt; ++i) {
        if (SDL_Texture* t = loadTextureFile("icons/fight/pet" + std::to_string(m_petSpecies) + "-" +
                                             std::to_string(m_fight.petStage) + "-2-" + std::to_string(i) + ".png")) {
            m_fight.petMagicFrames.push_back(t);
        }
    }
    for (int aid : m_encData.actionIds) {
        if (SDL_Texture* t = loadTextureFile("icons/" + std::to_string(aid) + ".png")) {
            m_fight.monActionFrames.push_back(t);
        }
    }
    m_fight.petHeadTex = loadTextureFile("icons/fight/head_pic/pet" + std::to_string(m_petSpecies) +
                                         "_level_" + std::to_string(m_fight.petStage) + ".png");
    if (m_encData.iconId > 0) {
        m_fight.monHeadTex = loadTextureFile("icons/" + std::to_string(m_encData.iconId) + ".png");
    }
    m_encStage = EncounterStage::Fight;
}

void App::enterEncounterPrize() {
    m_encResultSummaryUtf8.clear();
    setEncounterDialogText("小小年纪,厉害啊!接着,这是你应得的奖励!");
    m_encStage = EncounterStage::PrizeIntro;
}

void App::applyEncounterPrizeAndShow() {
    m_encResultSummaryUtf8.clear();
    if (m_encData.selecAAR == 2) {
        m_encResultSummaryUtf8 = "金币 + " + std::to_string(m_encData.afterWarMoney);
        m_playerGold = std::max(0, m_playerGold + m_encData.afterWarMoney);
        if (m_encData.afterWarDropItemId > 0) {
            auto it = m_items.find(m_encData.afterWarDropItemId);
            std::string itemName = (it != m_items.end()) ? it->second.nameUtf8 : std::to_string(m_encData.afterWarDropItemId);
            m_encResultSummaryUtf8 += ", " + itemName + "+ 1 ";
            addInventoryItem(m_encData.afterWarDropItemId, 1);
        }
    } else if (m_encData.selecAAR == 4 && m_encData.afterAnswerCount != 0) {
        const int val = m_encData.afterAnswerCount;
        switch (m_encData.afterAnswerRewards) {
            case 1:
                m_encResultSummaryUtf8 = "金币 + " + std::to_string(val);
                m_playerGold = std::max(0, m_playerGold + val);
                break;
            case 2:
                m_encResultSummaryUtf8 = "经验 + " + std::to_string(val);
                m_petExp = std::max(0, m_petExp + val);
                checkAndApplyPetUpgrade();
                break;
            case 3: {
                int add = (m_petMood + val > m_petMaxMood) ? (m_petMaxMood - m_petMood) : val;
                m_encResultSummaryUtf8 = "心情 + " + std::to_string(add);
                m_petMood = std::clamp(m_petMood + add, 0, m_petMaxMood);
                break;
            }
            case 4: {
                int add = (m_petCleanness + val > m_petMaxCleanness) ? (m_petMaxCleanness - m_petCleanness) : val;
                m_encResultSummaryUtf8 = "清洁 + " + std::to_string(add);
                m_petCleanness = std::clamp(m_petCleanness + add, 0, m_petMaxCleanness);
                break;
            }
            case 5: {
                int add = (m_petEnergy + val > m_petMaxEnergy) ? (m_petMaxEnergy - m_petEnergy) : val;
                m_encResultSummaryUtf8 = "体力 + " + std::to_string(add);
                m_petEnergy = std::clamp(m_petEnergy + add, 0, m_petMaxEnergy);
                break;
            }
            case 6: {
                int add = (m_petMaxHunger < m_petHunger) ? 0 : val;
                m_encResultSummaryUtf8 = "饥饿 + " + std::to_string(add);
                m_petHunger = std::clamp(m_petHunger + add, 0, m_petMaxHunger);
                break;
            }
            case 7: {
                int add = (m_petDear + val > m_petMaxDear) ? (m_petMaxDear - m_petDear) : val;
                m_encResultSummaryUtf8 = "亲密 + " + std::to_string(add);
                m_petDear = std::clamp(m_petDear + add, 0, m_petMaxDear);
                break;
            }
            case 8:
                m_encResultSummaryUtf8 = "智力 + " + std::to_string(val);
                m_petWisdom += val;
                break;
            case 9:
                m_encResultSummaryUtf8 = "魅力 + " + std::to_string(val);
                m_petAgility += val;
                break;
            case 10:
                m_encResultSummaryUtf8 = "武力 + " + std::to_string(val);
                m_petStrength += val;
                break;
            default:
                break;
        }
    }
    if (m_hasLoadedPet && !m_opts.smokeTest) savePetAndStudyState();
    if (m_encResultSummaryUtf8.empty()) {
        finishEncounter(true);
    } else {
        m_encStage = EncounterStage::PrizeResult;
    }
}

void App::enterEncounterPunish() {
    m_encResultSummaryUtf8.clear();
    setEncounterDialogText("哼,花拳绣腿一个,回去继续修炼吧 !");
    m_encStage = EncounterStage::PunishIntro;
}

void App::applyEncounterPunishAndShow() {
    m_encResultSummaryUtf8.clear();
    int val = std::abs(m_encData.fallWarCount);
    if ((m_encData.selecAAR == 2 || m_encData.selecAAR == 4) && val != 0) {
        switch (m_encData.fallWarRewards) {
            case 1: {
                int sub = std::min(m_playerGold, val);
                m_encResultSummaryUtf8 = "金币 - " + std::to_string(sub);
                m_playerGold = std::max(0, m_playerGold - sub);
                break;
            }
            case 2: {
                int sub = std::min(m_petExp, val);
                m_encResultSummaryUtf8 = "经验 - " + std::to_string(sub);
                m_petExp = std::max(0, m_petExp - sub);
                break;
            }
            case 3: {
                int sub = std::min(m_petMood, val);
                m_encResultSummaryUtf8 = "心情 - " + std::to_string(sub);
                m_petMood = std::max(0, m_petMood - sub);
                break;
            }
            case 4: {
                int sub = std::min(m_petCleanness, val);
                m_encResultSummaryUtf8 = "清洁 - " + std::to_string(sub);
                m_petCleanness = std::max(0, m_petCleanness - sub);
                break;
            }
            case 5: {
                int sub = std::min(m_petEnergy, val);
                m_encResultSummaryUtf8 = "体力 - " + std::to_string(sub);
                m_petEnergy = std::max(0, m_petEnergy - sub);
                break;
            }
            case 6: {
                int sub = std::min(m_petHunger, val);
                m_encResultSummaryUtf8 = "饥饿 - " + std::to_string(sub);
                m_petHunger = std::max(0, m_petHunger - sub);
                break;
            }
            case 7: {
                int sub = std::min(m_petDear, val);
                m_encResultSummaryUtf8 = "亲密 - " + std::to_string(sub);
                m_petDear = std::max(0, m_petDear - sub);
                break;
            }
            case 8: {
                int sub = std::min(m_petWisdom, val);
                m_encResultSummaryUtf8 = "智力 - " + std::to_string(sub);
                m_petWisdom = std::max(0, m_petWisdom - sub);
                break;
            }
            case 9: {
                int sub = std::min(m_petAgility, val);
                m_encResultSummaryUtf8 = "魅力 - " + std::to_string(sub);
                m_petAgility = std::max(0, m_petAgility - sub);
                break;
            }
            case 10: {
                int sub = std::min(m_petStrength, val);
                m_encResultSummaryUtf8 = "武力 - " + std::to_string(sub);
                m_petStrength = std::max(0, m_petStrength - sub);
                break;
            }
            default:
                break;
        }
    }
    if (m_hasLoadedPet && !m_opts.smokeTest) savePetAndStudyState();
    if (m_encResultSummaryUtf8.empty()) {
        finishEncounter(false);
    } else {
        m_encStage = EncounterStage::PunishResult;
    }
}

void App::finishEncounter(bool isWin) {
    m_hudOverlay = HudOverlay::None;
    m_encStage = EncounterStage::None;
    m_encTipOpen = false;
    m_activeMonsterIdx = -1;
    if (isWin) {
        for (auto it = m_mapMonsters.begin(); it != m_mapMonsters.end(); ++it) {
            if (it->mapItemId == m_encData.mapItemId) {
                m_mapMonsters.erase(it);
                break;
            }
        }
    } else if (m_petEnergy < 2) {
        enterHome(1, 55, 222);
    }
    if (m_hasLoadedPet && !m_opts.smokeTest) savePetAndStudyState();
}

void App::updateEncounter(double dt) {
    if (m_encTipOpen) return;
    if (m_encStage == EncounterStage::Fight) {
        if (!m_fight.buttonsVisible && !m_fight.petAttacking && !m_fight.monAttacking) {
            m_fight.atbTimer += dt;
            while (m_fight.atbTimer >= 0.4) {
                m_fight.atbTimer -= 0.4;
                m_fight.petAtb += m_fight.petAtbSpeed;
                if (m_fight.petAtb >= m_fight.petAtbMax) {
                    m_fight.petAtb = m_fight.petAtbMax;
                    m_fight.buttonsVisible = true;
                    break;
                }
                m_fight.monAtb += m_fight.monAtbSpeed;
                if (m_fight.monAtb >= m_fight.monAtbMax) {
                    m_fight.monAtb = m_fight.monAtbMax;
                    m_fight.monFrameIdx = 0;
                    m_fight.monAttacking = true;
                    m_fight.attackTimer = 0.0;
                    playGameSound("icons/sound/fight_monster_" + std::to_string(m_encData.soundMonsterIdx) + ".mp3");
                    break;
                }
            }
        }
        if (m_fight.petAttacking || m_fight.monAttacking) {
            m_fight.attackTimer += dt;
            while (m_fight.attackTimer >= 0.1 && (m_fight.petAttacking || m_fight.monAttacking)) {
                m_fight.attackTimer -= 0.1;
                if (m_fight.monAttacking) {
                    int monTotal = std::max(1, static_cast<int>(m_fight.monActionFrames.size()));
                    if (m_fight.monFrameIdx < monTotal - 1) {
                        ++m_fight.monFrameIdx;
                    } else {
                        m_fight.monFrameIdx = 0;
                        m_fight.monAtb = 0;
                        m_fight.monAttacking = false;
                        m_fight.petHp -= m_fight.monDmgToPet;
                        if (m_fight.petHp < 1) {
                            m_fight.petHp = 0;
                            applyEncounterCost();
                            playGameSound("icons/sound/战斗失败音效.mp3");
                            applyEnergyPercentLoss(-0.05);
                            enterEncounterPunish();
                            return;
                        }
                    }
                }
                if (m_fight.petAttacking) {
                    const auto& pFrames = (m_fight.attackType == 1) ? m_fight.petMagicFrames : m_fight.petPhysFrames;
                    int petTotal = std::max(1, static_cast<int>(pFrames.size()));
                    if (m_fight.petFrameIdx < petTotal - 1) {
                        ++m_fight.petFrameIdx;
                    } else {
                        m_fight.petFrameIdx = 0;
                        m_fight.petAttacking = false;
                        int dmg = (m_fight.attackType == 1) ? m_fight.petMagicDmg : m_fight.petPhysDmg;
                        m_fight.monHp -= dmg;
                        if (m_fight.monHp < 1) {
                            m_fight.monHp = 0;
                            playGameSound("icons/sound/战斗胜利音效.mp3");
                            m_fight.dieDiv = 2;
                            m_fight.dieTimer = 0.0;
                            m_encStage = EncounterStage::MonsterDie;
                            return;
                        }
                    }
                }
            }
        }
    } else if (m_encStage == EncounterStage::MonsterDie) {
        m_fight.dieTimer += dt;
        while (m_fight.dieTimer >= 0.5) {
            m_fight.dieTimer -= 0.5;
            m_fight.dieDiv <<= 1;
            if (m_fight.dieDiv > 128) {
                applyEncounterCost();
                enterEncounterPrize();
                return;
            }
        }
    }
}

void App::handleEncounterClick(int lx, int ly) {
    if (m_encTipOpen) {
        bool wasPressed = m_encTipClosePressed;
        m_encTipClosePressed = false;
        if (wasPressed && hitRect(lx, ly, 229, 79, 20, 20)) {
            m_encTipOpen = false;
            EncTipAction act = m_encTipAction;
            m_encTipAction = EncTipAction::None;
            if (act == EncTipAction::CloseEncounter) {
                finishEncounter(false);
            } else if (act == EncTipAction::ResumeFightAfterRunFail) {
                m_fight.petAtb = 0;
                m_fight.buttonsVisible = false;
                m_fight.atbTimer = 0.0;
            } else if (act == EncTipAction::ResumeSelectMenu) {
                m_encData.selecAAR &= ~1;
                m_encData.canRunaway = false;
            }
        }
        return;
    }

    auto advanceDialogPage = [&]() -> bool {
        if (m_encDialogPageStart + 3 < static_cast<int>(m_encDialogLines.size())) {
            m_encDialogPageStart += 3;
            return true;
        }
        return false;
    };

    if (m_encStage == EncounterStage::MapEventMsg) {
        if (!advanceDialogPage()) {
            if (m_activeMapEventIdx >= 0 && static_cast<size_t>(m_activeMapEventIdx) < m_mapEvents.size()) {
                auto& ev = m_mapEvents[static_cast<size_t>(m_activeMapEventIdx)];
                ev.enable = 0;
                ev.visible = 0;
                saveMapRunData(m_currentMapId, ev.mapItemId, 0, 0);
            }
            m_activeMapEventIdx = -1;
            m_hudOverlay = HudOverlay::None;
            m_encStage = EncounterStage::None;
            if (m_savedWasWalking) {
                m_walkPath = m_savedWalkPath;
                m_stepTargetTileX = m_savedStepTargetX;
                m_stepTargetTileY = m_savedStepTargetY;
                m_pendingAction = m_savedPendingAction;
                m_isWalking = true;
            }
        }
        return;
    }

    if (m_encStage == EncounterStage::SelectIntro) {
        if (!advanceDialogPage()) {
            m_encStage = EncounterStage::SelectMenu;
        }
        return;
    }

    if (m_encStage == EncounterStage::SelectMenu) {
        if ((m_encData.selecAAR & 4) != 0 &&
            hitRect(lx, ly, m_encSelectRects[0].x, m_encSelectRects[0].y, m_encSelectRects[0].w, m_encSelectRects[0].h)) {
            startEncounterAnswer();
        } else if ((m_encData.selecAAR & 2) != 0 &&
                   hitRect(lx, ly, m_encSelectRects[1].x, m_encSelectRects[1].y, m_encSelectRects[1].w, m_encSelectRects[1].h)) {
            startEncounterFight();
        } else if ((m_encData.selecAAR & 1) != 0 &&
                   hitRect(lx, ly, m_encSelectRects[2].x, m_encSelectRects[2].y, m_encSelectRects[2].w, m_encSelectRects[2].h)) {
            int opp = (m_petLevel - m_encData.level) * 5 + 50;
            if ((std::rand() % 100) < opp) {
                int lost = applyEnergyPercentLoss(-0.03);
                showEncounterTip({"逃跑成功 !", "扣除体力 " + std::to_string(lost)}, 110, 120, EncTipAction::CloseEncounter);
            } else {
                showEncounterTip({"想逃跑，没那么容易!"}, 86, 120, EncTipAction::ResumeSelectMenu);
            }
        }
        return;
    }

    if (m_encStage == EncounterStage::AnswerIntro) {
        if (!advanceDialogPage()) {
            m_encStage = EncounterStage::AnswerChoices;
        }
        return;
    }

    if (m_encStage == EncounterStage::AnswerChoices) {
        std::string chosen;
        if (hitRect(lx, ly, m_encAnswerRects[0].x, m_encAnswerRects[0].y, m_encAnswerRects[0].w, m_encAnswerRects[0].h)) {
            chosen = "[A]";
        } else if (hitRect(lx, ly, m_encAnswerRects[1].x, m_encAnswerRects[1].y, m_encAnswerRects[1].w, m_encAnswerRects[1].h)) {
            chosen = "[B]";
        } else if (hitRect(lx, ly, m_encAnswerRects[2].x, m_encAnswerRects[2].y, m_encAnswerRects[2].w, m_encAnswerRects[2].h)) {
            chosen = "[C]";
        }
        if (!chosen.empty()) {
            applyEncounterCost();
            if (chosen == m_encQuestion.rightAnswer) {
                enterEncounterPrize();
            } else {
                enterEncounterPunish();
            }
        }
        return;
    }

    if (m_encStage == EncounterStage::Fight && m_fight.buttonsVisible) {
        if (hitRect(lx, ly, 40, 158, 52, 28)) {
            playGameSound("icons/sound/fight_pet" + std::to_string(m_petSpecies) +
                          "_level_" + std::to_string(m_fight.petStage) + "_physical.mp3");
            m_fight.petAtb = 0;
            m_fight.buttonsVisible = false;
            m_fight.petFrameIdx = 0;
            m_fight.attackType = 0;
            m_fight.petAttacking = true;
            m_fight.attackTimer = 0.0;
        } else if (hitRect(lx, ly, 7, 196, 52, 30)) {
            playGameSound("icons/sound/fight_pet" + std::to_string(m_petSpecies) +
                          "_level_" + std::to_string(m_fight.petStage) + "_magic.mp3");
            m_fight.petAtb = 0;
            m_fight.buttonsVisible = false;
            m_fight.petFrameIdx = 0;
            m_fight.attackType = 1;
            m_fight.petAttacking = true;
            m_fight.attackTimer = 0.0;
        } else if (hitRect(lx, ly, 92, 196, 26, 30)) {
            bool ok = false;
            if (m_encData.canRunaway) {
                int opp = (m_petLevel - m_encData.level) * 5 + 50;
                if ((std::rand() % 100) < opp) ok = true;
            }
            if (ok) {
                int lost = applyEnergyPercentLoss(-0.03);
                applyEncounterCost();
                showEncounterTip({"逃跑成功 !", "扣除体力 " + std::to_string(lost)}, 110, 120, EncTipAction::CloseEncounter);
            } else {
                showEncounterTip({"想逃跑，没那么容易!"}, 86, 120, EncTipAction::ResumeFightAfterRunFail);
            }
        }
        return;
    }

    if (m_encStage == EncounterStage::PrizeIntro) {
        if (!advanceDialogPage()) {
            applyEncounterPrizeAndShow();
        }
        return;
    }

    if (m_encStage == EncounterStage::PrizeResult) {
        finishEncounter(true);
        return;
    }

    if (m_encStage == EncounterStage::PunishIntro) {
        if (!advanceDialogPage()) {
            applyEncounterPunishAndShow();
        }
        return;
    }

    if (m_encStage == EncounterStage::PunishResult) {
        finishEncounter(false);
    }
}

void App::renderEncounterOverlay() {
    SDL_Rect full{0, 0, kLogicalW, kLogicalH};
    const SDL_Color white{255, 255, 255, 255};

    if (m_encStage == EncounterStage::Fight || m_encStage == EncounterStage::MonsterDie) {
        if (m_fightBackTex) SDL_RenderCopy(m_renderer, m_fightBackTex, nullptr, &full);

        // Pet & Monster animations (drawn at (0, 0) with native dimensions, matching random_trigger_fight.c)
        auto drawFullFrame = [&](SDL_Texture* tex) {
            if (!tex) return;
            int tw = kLogicalW, th = kLogicalH;
            SDL_QueryTexture(tex, nullptr, nullptr, &tw, &th);
            SDL_Rect dst{0, 0, tw, th};
            SDL_RenderCopy(m_renderer, tex, nullptr, &dst);
        };
        if (m_encStage == EncounterStage::Fight) {
            const auto& pFrames = (m_fight.attackType == 1 && m_fight.petAttacking)
                                      ? m_fight.petMagicFrames
                                      : m_fight.petPhysFrames;
            if (!pFrames.empty()) {
                SDL_Texture* pt = pFrames[static_cast<size_t>(std::clamp(m_fight.petFrameIdx, 0, static_cast<int>(pFrames.size()) - 1))];
                drawFullFrame(pt);
            }
            if (!m_fight.monActionFrames.empty()) {
                SDL_Texture* mt = m_fight.monActionFrames[static_cast<size_t>(std::clamp(m_fight.monFrameIdx, 0, static_cast<int>(m_fight.monActionFrames.size()) - 1))];
                drawFullFrame(mt);
            }
        } else {
            if (!m_fight.petPhysFrames.empty()) {
                drawFullFrame(m_fight.petPhysFrames[0]);
            }
            if (!m_fight.monActionFrames.empty()) {
                drawFullFrame(m_fight.monActionFrames[0]);
            }
            if (m_fightBackTex) {
                for (int d = 2; d <= m_fight.dieDiv; d <<= 1) {
                    int stripH = std::max(1, 160 / d);
                    int fillH = std::max(1, stripH / 2);
                    for (int i = 0; i < d; ++i) {
                        int dstY = i * stripH + fillH + 80;
                        if (dstY >= kLogicalH) break;
                        int h = std::min(fillH, kLogicalH - dstY);
                        SDL_Rect srect{160, dstY, 160, h};
                        SDL_Rect drect{160, dstY, 160, h};
                        SDL_RenderCopy(m_renderer, m_fightBackTex, &srect, &drect);
                    }
                }
            }
        }

        // HP & ATB bars (117x17 back, 109x11 fill)
        auto drawBar = [&](int bx, int by, SDL_Texture* fillTex, int val, int maxVal, const std::string& label, int textX, bool rightAligned) {
            if (m_fightSlotBackTex) {
                SDL_Rect bdst{bx, by, 117, 17};
                SDL_RenderCopy(m_renderer, m_fightSlotBackTex, nullptr, &bdst);
            }
            if (fillTex && maxVal > 0) {
                int fw = std::clamp((val * 109) / maxVal, 0, 109);
                if (fw > 0) {
                    SDL_Rect fsrc{0, 0, fw, 11};
                    SDL_Rect fdst{rightAligned ? (bx + (109 - fw) + 4) : (bx + 4), by + 3, fw, 11};
                    SDL_RenderCopy(m_renderer, fillTex, &fsrc, &fdst);
                }
            }
            m_text.drawText(m_renderer, label, bx + textX, by + 2, 10, white, false, 0, false);
        };

        drawBar(34, 7, m_fightSlotBloodTex, m_fight.petHp, m_fight.petMaxHp,
                "HP " + std::to_string(m_fight.petHp) + "/" + std::to_string(m_fight.petMaxHp), 16, false);
        drawBar(34, 26, m_fightSlotEnergyTex, m_fight.petAtb, m_fight.petAtbMax,
                std::to_string(m_fight.petAtb) + "/" + std::to_string(m_fight.petAtbMax), 16, false);
        drawBar(169, 7, m_fightSlotBloodTex, m_fight.monHp, m_fight.monMaxHp,
                std::to_string(m_fight.monHp) + "/" + std::to_string(m_fight.monMaxHp) + " HP", 36, true);
        drawBar(169, 26, m_fightSlotEnergyTex, m_fight.monAtb, m_fight.monAtbMax,
                std::to_string(m_fight.monAtb) + "/" + std::to_string(m_fight.monAtbMax), 36, true);

        if (m_fight.petHeadTex) {
            SDL_Rect ph{0, 0, 45, 46};
            SDL_RenderCopy(m_renderer, m_fight.petHeadTex, nullptr, &ph);
        }
        if (m_fight.monHeadTex) {
            SDL_Rect mh{275, 0, 45, 46};
            SDL_RenderCopy(m_renderer, m_fight.monHeadTex, nullptr, &mh);
        }

        if (m_encStage == EncounterStage::Fight && m_fight.buttonsVisible) {
            if (m_fightRingTex) {
                SDL_Rect rdst{30, 169, 70, 68};
                SDL_RenderCopy(m_renderer, m_fightRingTex, nullptr, &rdst);
            }
            if (m_fightBtnPhysTex) {
                SDL_Rect pdst{40, 158, 52, 28};
                SDL_RenderCopy(m_renderer, m_fightBtnPhysTex, nullptr, &pdst);
            }
            if (m_fightBtnMagicTex) {
                SDL_Rect mdst{7, 196, 52, 30};
                SDL_RenderCopy(m_renderer, m_fightBtnMagicTex, nullptr, &mdst);
            }
            if (m_fightBtnRunTex) {
                SDL_Rect rbdst{92, 196, 26, 30};
                SDL_RenderCopy(m_renderer, m_fightBtnRunTex, nullptr, &rbdst);
            }
        }
    } else {
        // Dialog-based encounter stages (Select / Answer / Prize / Punish / MapEventMsg)
        if (m_encStage != EncounterStage::MapEventMsg && m_encMonsterPreviewTex) {
            SDL_Rect mdst{0, -60, kLogicalW, kLogicalH};
            SDL_RenderCopy(m_renderer, m_encMonsterPreviewTex, nullptr, &mdst);
        }
        if (m_dialogBackTex) SDL_RenderCopy(m_renderer, m_dialogBackTex, nullptr, &full);
        if (m_encStage != EncounterStage::MapEventMsg && !m_encData.nameUtf8.empty()) {
            m_text.drawText(m_renderer, m_encData.nameUtf8, 22, 138, 12, white, false, 0, false);
        }

        if (m_encStage == EncounterStage::SelectMenu) {
            int idx = 1;
            int y = 158;
            auto drawOpt = [&](int slot, const std::string& label) {
                std::string txt = std::to_string(idx++) + label;
                int w = 0, h = 0;
                m_text.measureText(txt, 12, true, 0, w, h);
                m_encSelectRects[static_cast<size_t>(slot)] = SDL_Rect{10, y, w, h};
                m_text.drawText(m_renderer, txt, 10, y, 12, white, true, 0, false);
                SDL_SetRenderDrawColor(m_renderer, 255, 255, 255, 255);
                SDL_RenderDrawLine(m_renderer, 10, y + h, 10 + w, y + h);
                y += h + 2;
            };
            if ((m_encData.selecAAR & 4) != 0) drawOpt(0, ". 答题");
            else m_encSelectRects[0] = SDL_Rect{0, 0, 0, 0};
            if ((m_encData.selecAAR & 2) != 0) drawOpt(1, ". 战斗");
            else m_encSelectRects[1] = SDL_Rect{0, 0, 0, 0};
            if ((m_encData.selecAAR & 1) != 0) drawOpt(2, ". 逃跑");
            else m_encSelectRects[2] = SDL_Rect{0, 0, 0, 0};
        } else if (m_encStage == EncounterStage::AnswerChoices) {
            const int ys[3] = {157, 176, 195};
            for (int k = 0; k < 3; ++k) {
                int w = 0, h = 0;
                m_text.measureText(m_encQuestion.optionsUtf8[static_cast<size_t>(k)], 12, true, 0, w, h);
                m_encAnswerRects[static_cast<size_t>(k)] = SDL_Rect{10, ys[k], std::max(w, 60), std::max(h, 16)};
                m_text.drawText(m_renderer, m_encQuestion.optionsUtf8[static_cast<size_t>(k)],
                                10, ys[k], 12, white, true, 0, false);
            }
        } else if (m_encStage == EncounterStage::PrizeResult || m_encStage == EncounterStage::PunishResult) {
            m_text.drawText(m_renderer, m_encResultSummaryUtf8, 15, 168, 12, white, true, 290, false);
        } else {
            for (int row = 0; row < 3; ++row) {
                int li = m_encDialogPageStart + row;
                if (li >= 0 && li < static_cast<int>(m_encDialogLines.size())) {
                    m_text.drawText(m_renderer, m_encDialogLines[static_cast<size_t>(li)],
                                    10, 157 + row * 18, 12, white, true, 280, false);
                }
            }
            if (m_dialogNextOriginTex) {
                SDL_Rect ndst{290, 210, 16, 16};
                SDL_RenderCopy(m_renderer, m_dialogNextOriginTex, nullptr, &ndst);
            }
        }
    }

    if (m_encTipOpen) {
        if (m_tipBlankTex) SDL_RenderCopy(m_renderer, m_tipBlankTex, nullptr, &full);
        SDL_Texture* ctex = m_encTipClosePressed ? m_tipClosePressTex : m_tipCloseOriginTex;
        if (ctex) {
            SDL_Rect cdst{229, 79, 20, 20};
            SDL_RenderCopy(m_renderer, ctex, nullptr, &cdst);
        }
        for (size_t i = 0; i < m_encTipLines.size(); ++i) {
            m_text.drawText(m_renderer, m_encTipLines[i], m_encTipX, m_encTipY + static_cast<int>(i) * 18,
                            12, white, true, 0, false);
        }
    }
}

int App::run() {
    if (!initSdl(m_opts.smokeTest)) return 1;
    if (!loadResources()) return 2;

    if (m_opts.smokeTest) {
        m_muted = true; // validate Mix_LoadMUS cleanly without playing speaker audio
        m_playerGold = 1000;
        m_scene = SceneKind::StartMenu;
        render();

        // 0. Verify both AVI videos decode (320x240 XVID video + MP3 audio) and render cleanly
        for (const char* vid : {"head_movie.avi", "demo.avi"}) {
            if (!startVideo(vid, vid, SceneKind::StartMenu)) {
                std::cerr << "[SmokeTest] FAIL: Failed to open video " << vid << "\n";
                return 12;
            }
            for (int step = 0; step < 12; ++step) {
                m_videoPlayer.update(0.05);
            }
            render();
            if (m_videoPlayer.width() != 320 || m_videoPlayer.height() != 240 ||
                m_videoPlayer.decodedVideoFrames() < 5 || m_videoPlayer.decodedAudioFrames() < 1) {
                std::cerr << "[SmokeTest] FAIL: Video decode check failed for " << vid
                          << " (" << m_videoPlayer.width() << "x" << m_videoPlayer.height()
                          << ", vFrames=" << m_videoPlayer.decodedVideoFrames()
                          << ", aFrames=" << m_videoPlayer.decodedAudioFrames() << ")\n";
                return 13;
            }
            finishVideo();
        }

        // 1. Verify all 3 rooms of Home (T_room) — mark task0_hint0 in memory during smoke test
        m_taskDb.setKeyValue("task0_hint0", "宠物之家帮助");
        for (int r = 0; r < 3; ++r) {
            if (!enterHome(r, 120, 200)) return 3;
            render();
        }
        m_menuOpen = true;
        render();
        m_menuOpen = false;

        // 2. Verify all 29 world maps load cleanly with accurate BGM resolution
        m_taskDb.setKeyValue("task0_hint1", "新手村帮助");
        m_taskDb.setKeyValue("task0_hint2", "战斗地图帮助");
        int totalNpcs = 0;
        int totalMonsters = 0;
        for (int mid = 1; mid <= 29; ++mid) {
            if (!enterMap(mid)) {
                std::cerr << "[SmokeTest] FAIL: Map " << mid << " failed to load\n";
                return 4;
            }
            if (m_audioReady) {
                if ((mid == 10 || mid == 28) && !m_currentMusicName.empty()) {
                    std::cerr << "[SmokeTest] FAIL: Map " << mid
                              << " should stop BGM rather than substituting wrong track ("
                              << m_currentMusicName << ")\n";
                    return 14;
                }
                if (mid == 18 && m_currentMusicName != "bmusic18to27.mp3") {
                    std::cerr << "[SmokeTest] FAIL: Map 18 expected bmusic18to27.mp3, got '"
                              << m_currentMusicName << "'\n";
                    return 15;
                }
            }
            totalNpcs += static_cast<int>(m_mapNpcs.size());
            totalMonsters += static_cast<int>(m_mapMonsters.size());
            render();
        }

        // 3. Regression checks for Map 18 (portal green arrow click-through + no giant wild monsters + bmusic18to27.mp3)
        if (!std::filesystem::exists(fsFromUtf8(assetUsrDiskPath("sound/bmusic18to27.mp3")))) {
            std::cerr << "[SmokeTest] FAIL: assets/usrdisk/sound/bmusic18to27.mp3 missing\n";
            return 16;
        }
        if (!enterMap(18, 8, 6)) {
            std::cerr << "[SmokeTest] FAIL: Unable to enter Map 18 at (8,6)\n";
            return 7;
        }
        if (m_audioReady && m_currentMusicName != "bmusic18to27.mp3") {
            std::cerr << "[SmokeTest] FAIL: Map 18 BGM mismatch: " << m_currentMusicName << "\n";
            return 17;
        }
        int map18VisibleMonsters = 0;
        for (const auto& mon : m_mapMonsters) {
            if (mon.visible) ++map18VisibleMonsters;
        }
        if (map18VisibleMonsters != 0) {
            std::cerr << "[SmokeTest] FAIL: Expected 0 visible monsters on Map 18, got "
                      << map18VisibleMonsters << "\n";
            return 8;
        }
        int cam18X = 0, cam18Y = 0;
        getCameraOrigin(cam18X, cam18Y);
        int arrowLx = 10 * m_map.gridWidth + m_map.gridWidth / 2 - cam18X;
        int arrowLy = 10 * m_map.gridHeight + m_map.gridHeight / 2 - cam18Y;
        bool dummyRun = true;
        handleMouseUp(arrowLx, arrowLy, dummyRun);
        if (m_hudOverlay != HudOverlay::None ||
            m_pendingAction.kind != PendingMapAction::Kind::Portal ||
            m_pendingAction.targetMapId != 4) {
            std::cerr << "[SmokeTest] FAIL: Clicking Map 18 portal arrow (10,10) did not route to Map 4 portal"
                      << " (overlay=" << static_cast<int>(m_hudOverlay)
                      << ", action=" << static_cast<int>(m_pendingAction.kind)
                      << ", targetMap=" << m_pendingAction.targetMapId << ")\n";
            return 9;
        }

        // 4. Verify Map 6 fixed boss monster (ID=33554433 卡罗格) uses overworld Carton & battle Wait frames
        if (!enterMap(6)) {
            std::cerr << "[SmokeTest] FAIL: Unable to enter Map 6\n";
            return 10;
        }
        bool foundMap6Boss = false;
        for (const auto& mon : m_mapMonsters) {
            if (mon.monsterId == 33554433 && mon.visible && !mon.frames.empty() && !mon.battleFrames.empty()) {
                foundMap6Boss = true;
                break;
            }
        }
        if (!foundMap6Boss) {
            std::cerr << "[SmokeTest] FAIL: Map 6 fixed boss (33554433) missing visible Carton/Wait frames\n";
            return 11;
        }

        // 5. Verify BFS + smooth walk on Map 2 (绿雪森林)
        enterMap(2, 24, 19);
        auto bfs = computeBfsPath(24, 19, 4, 5);
        if (bfs.size() < 10) {
            std::cerr << "[SmokeTest] FAIL: Expected >=10 BFS steps on Map 2, got " << bfs.size() << "\n";
            return 5;
        }
        startWalkTo(4, 5, PendingMapAction{});
        double sx = m_petPxX, sy = m_petPxY;
        for (int i = 0; i < 6; ++i) update(0.05);
        double moved = std::hypot(m_petPxX - sx, m_petPxY - sy);
        if (moved < 10.0 || moved > 40.0 || !m_isWalking) {
            std::cerr << "[SmokeTest] FAIL: Smooth walk check failed on Map 2 (moved=" << moved << ")\n";
            return 6;
        }

        // 6. Verify Items.ini catalog + Town NPC dialog + Shop buy/sell + Hospital heal + Library + Backpack
        if (m_items.size() < 250) {
            std::cerr << "[SmokeTest] FAIL: Expected >=250 items in Items.ini, got " << m_items.size() << "\n";
            return 18;
        }
        int shopTotalCount = 0;
        for (int tab = 0; tab < 3; ++tab) {
            auto tabIds = getShopCatalogIds(tab);
            shopTotalCount += static_cast<int>(tabIds.size());
            for (int id : tabIds) {
                if (!getItemIconTexture(m_items.at(id))) {
                    std::cerr << "[SmokeTest] FAIL: Missing icon texture for shop item " << id << "\n";
                    return 39;
                }
            }
        }
        if (shopTotalCount < 100) {
            std::cerr << "[SmokeTest] FAIL: Expected >=100 InShop catalog items, got " << shopTotalCount << "\n";
            return 19;
        }
        auto homeTalismanIt = m_items.find(17629185);
        if (homeTalismanIt == m_items.end() || !getItemIconTexture(homeTalismanIt->second)) {
            std::cerr << "[SmokeTest] FAIL: Missing icon texture for 回家符 (17629185)\n";
            return 40;
        }

        // Town NPC walk + dialog check on Map 2 (瑞希尔 at Pos=(21, 7))
        if (!enterMap(2, 23, 10)) {
            std::cerr << "[SmokeTest] FAIL: Unable to enter Map 2 at (23,10)\n";
            return 20;
        }
        int cam2X = 0, cam2Y = 0;
        getCameraOrigin(cam2X, cam2Y);
        int npcLx = 21 * m_map.gridWidth + m_map.gridWidth / 2 - cam2X;
        int npcLy = 7 * m_map.gridHeight + m_map.gridHeight / 2 - cam2Y;
        handleMouseUp(npcLx, npcLy, dummyRun);
        for (int i = 0; i < 200 && m_hudOverlay == HudOverlay::None; ++i) {
            update(0.05);
        }
        if (m_hudOverlay != HudOverlay::NpcDialog ||
            m_activeNpcNameUtf8.empty() || m_activeNpcWordsUtf8.empty()) {
            std::cerr << "[SmokeTest] FAIL: Map 2 NPC click did not open NpcDialog\n";
            return 21;
        }
        render();
        closeActiveOverlay();

        // Town Shop Greeting -> Menu -> Catalog -> BuyConfirm -> Buy -> Sell check
        openShop();
        if (m_shopStage != ShopStage::Greeting) {
            std::cerr << "[SmokeTest] FAIL: Shop did not start at Greeting stage\n";
            return 22;
        }
        render();
        handleShopClick(160, 180);
        if (m_shopStage != ShopStage::Menu) {
            std::cerr << "[SmokeTest] FAIL: Shop Greeting did not advance to Menu\n";
            return 23;
        }
        render();
        handleShopClick(30, 168);
        if (m_shopStage != ShopStage::Catalog || m_shopTab != 0) {
            std::cerr << "[SmokeTest] FAIL: Shop Menu option 1 did not open Catalog tab 0\n";
            return 24;
        }
        render();

        auto cat0 = getShopCatalogIds(0);
        if (cat0.empty()) {
            std::cerr << "[SmokeTest] FAIL: Empty Shop Catalog tab 0\n";
            return 25;
        }
        if (!m_shopScrollThumbTex || !m_shopScrollTrackTex || !m_shopScrollUpTex || !m_shopScrollDownTex) {
            std::cerr << "[SmokeTest] FAIL: Missing Shop scrollbar textures\n";
            return 34;
        }
        int maxCatRow = shopCatalogMaxRow(cat0.size());
        if (maxCatRow <= 0) {
            std::cerr << "[SmokeTest] FAIL: Expected scrollable catalog rows in tab 0\n";
            return 35;
        }
        handleMouseDown(146, 100);
        handleMouseMove(146, 165);
        handleMouseUp(146, 165, dummyRun);
        if (m_shopCatalogRow != maxCatRow) {
            std::cerr << "[SmokeTest] FAIL: Shop scrollbar thumb drag did not reach maxRow=" << maxCatRow
                      << " (got " << m_shopCatalogRow << ")\n";
            return 36;
        }
        handleShopClick(146, 84);
        if (m_shopCatalogRow != maxCatRow - 1) {
            std::cerr << "[SmokeTest] FAIL: Shop scrollbar up arrow did not step row back to " << (maxCatRow - 1)
                      << " (got " << m_shopCatalogRow << ")\n";
            return 37;
        }
        handleMouseDown(146, 95);
        handleMouseUp(146, 95, dummyRun);
        if (m_shopCatalogRow != 0) {
            std::cerr << "[SmokeTest] FAIL: Shop scrollbar track click did not return row to 0 (got "
                      << m_shopCatalogRow << ")\n";
            return 38;
        }
        render();

        int buyItemId = cat0.front();
        int buyPrice = m_items.at(buyItemId).price;
        auto countInBag = [&](int itemId) {
            int total = 0;
            for (const auto& s : getFilteredBag(0)) {
                if (s.itemId == itemId) total += s.count;
            }
            return total;
        };
        int beforeBagQty = countInBag(buyItemId);
        int beforeGold = m_playerGold;

        handleShopClick(25, 90);
        handleShopClick(40, 220);
        if (m_shopStage != ShopStage::BuyConfirm || m_shopSelectedItemId != buyItemId) {
            std::cerr << "[SmokeTest] FAIL: Shop Buy button did not open BuyConfirm\n";
            return 26;
        }
        render();
        handleShopClick(230, 212);
        if (m_shopStage != ShopStage::Catalog ||
            m_playerGold != beforeGold - buyPrice ||
            countInBag(buyItemId) != beforeBagQty + 1) {
            std::cerr << "[SmokeTest] FAIL: Shop purchase verification failed\n";
            return 27;
        }

        auto bag0 = getFilteredBag(0);
        int sellSlotIdx = -1;
        for (size_t i = 0; i < bag0.size(); ++i) {
            if (bag0[i].itemId == buyItemId) {
                sellSlotIdx = static_cast<int>(i);
                break;
            }
        }
        if (sellSlotIdx < 0 || sellSlotIdx >= 9) {
            std::cerr << "[SmokeTest] FAIL: Purchased item missing on Shop bag row 0\n";
            return 28;
        }
        int expectedSell = std::max(1, static_cast<int>(std::floor(buyPrice * 0.4)));
        int goldAfterBuy = m_playerGold;
        m_shopBagRow = 0;
        handleShopClick(165 + (sellSlotIdx % 3) * 41 + 16, 76 + (sellSlotIdx / 3) * 41 + 16);
        handleShopClick(260, 220);
        if (m_playerGold != goldAfterBuy + expectedSell ||
            countInBag(buyItemId) != beforeBagQty) {
            std::cerr << "[SmokeTest] FAIL: Shop sell verification failed\n";
            return 29;
        }
        m_shopStage = ShopStage::MoneyError; render();
        m_shopStage = ShopStage::HelpTip; render();
        closeActiveOverlay();

        // Town Hospital Tier 1 heal (Standing -> Diagnose -> Prescribe -> ConfirmPay -> HealedOk) + HealthyMsg
        m_petHealth = 45;
        openHospital();
        handleHospitalClick(210, 120);
        if (m_hospitalStage != HospitalStage::Diagnose || m_hospitalTier != 1) {
            std::cerr << "[SmokeTest] FAIL: Hospital nurse click did not trigger Tier 1 Diagnose\n";
            return 30;
        }
        render();
        handleHospitalClick(160, 180);
        if (m_hospitalStage != HospitalStage::Prescribe) {
            std::cerr << "[SmokeTest] FAIL: Hospital Diagnose did not advance to Prescribe\n";
            return 30;
        }
        render();
        handleHospitalClick(100, 180);
        if (m_hospitalStage != HospitalStage::ConfirmPay) {
            std::cerr << "[SmokeTest] FAIL: Hospital Prescribe did not advance to ConfirmPay\n";
            return 31;
        }
        render();
        int goldBeforeHeal = m_playerGold;
        handleHospitalClick(100, 180);
        if (m_hospitalStage != HospitalStage::HealedOk ||
            m_petHealth != m_petMaxHealth ||
            m_playerGold != goldBeforeHeal - 100) {
            std::cerr << "[SmokeTest] FAIL: Hospital payment/heal verification failed\n";
            return 32;
        }
        render();
        openHospital();
        handleHospitalClick(210, 120);
        if (m_hospitalStage != HospitalStage::HealthyMsg) {
            std::cerr << "[SmokeTest] FAIL: Healed pet did not receive Hospital HealthyMsg\n";
            return 33;
        }
        render();
        closeActiveOverlay();

        // Library & Backpack renders
        m_hudOverlay = HudOverlay::LibraryPreview; render();
        m_hudOverlay = HudOverlay::Backpack; render();

        // Home Bedroom sleeping & Bathroom bathing checks
        m_petEnergy = 55;
        m_petCleanness = 50;
        if (!m_sleepTrackTex) {
            std::cerr << "[SmokeTest] FAIL: Missing icons/track.png texture for Home sleep bar\n";
            return 41;
        }
        enterHome(2, 100, 200);
        handleMouseUp(270, 150, dummyRun);
        for (int i = 0; i < 200 && m_homeActivity != HomeActivity::Sleeping; ++i) {
            update(0.05);
        }
        if (m_homeActivity != HomeActivity::Sleeping) {
            std::cerr << "[SmokeTest] FAIL: Clicking Bedroom bed did not enter Sleeping state\n";
            return 42;
        }
        int energyBefore = m_petEnergy;
        for (int i = 0; i < 15; ++i) update(0.1);
        if (m_petEnergy <= energyBefore) {
            std::cerr << "[SmokeTest] FAIL: Sleeping did not restore pet energy\n";
            return 43;
        }
        render();
        handleMouseUp(120, 200, dummyRun);
        if (m_homeActivity != HomeActivity::None) {
            std::cerr << "[SmokeTest] FAIL: Clicking floor did not exit Sleeping state\n";
            return 44;
        }

        enterHome(0, 220, 200);
        handleMouseUp(40, 160, dummyRun);
        for (int i = 0; i < 200 && m_homeActivity != HomeActivity::Bathing; ++i) {
            update(0.05);
        }
        if (m_homeActivity != HomeActivity::Bathing) {
            std::cerr << "[SmokeTest] FAIL: Clicking Bathroom bathtub did not enter Bathing state\n";
            return 45;
        }
        int cleanBefore = m_petCleanness;
        for (int i = 0; i < 15; ++i) update(0.1);
        if (m_petCleanness <= cleanBefore) {
            std::cerr << "[SmokeTest] FAIL: Bathing did not restore pet cleanness\n";
            return 46;
        }
        render();
        handleMouseUp(180, 200, dummyRun);
        if (m_homeActivity != HomeActivity::None) {
            std::cerr << "[SmokeTest] FAIL: Clicking floor did not exit Bathing state\n";
            return 47;
        }

        // Dictionary (dict.bin) & all 7 Arena / School mini-games checks
        if (!m_dict.isLoaded() || m_dict.grades().size() < 20) {
            std::cerr << "[SmokeTest] FAIL: dict.bin failed or insufficient grades ("
                      << m_dict.grades().size() << ")\n";
            return 48;
        }
        auto l0Words = m_dict.loadLessonWords(m_dict.grades().front().lessons.front());
        if (l0Words.empty() || l0Words.front().word.empty() || l0Words.front().explanationUtf8.empty()) {
            std::cerr << "[SmokeTest] FAIL: dict.bin lesson 0 failed to decode word/explanation\n";
            return 49;
        }
        if (m_dict.readWordPicBytes(6).size() <= 1000) {
            std::cerr << "[SmokeTest] FAIL: dict.bin word 6 illustration missing or too small\n";
            return 50;
        }
        // #01 ~ #05 verification
        {
            CwjlWord w0, w28, w67;
            if (!m_dict.readWord(0, w0) || !w0.hasExample || w0.exampleUtf8.empty() ||
                m_dict.readWordExample(0) != w0.exampleUtf8) {
                std::cerr << "[SmokeTest] FAIL: #01 dict.bin example parsing failed\n";
                return 51;
            }
            if (!m_dict.readWord(28, w28) || w28.tongYinWords.size() != 2 ||
                m_dict.resolveRelatedWord(w28.tongYinWords[0]) != "to" ||
                m_dict.resolveRelatedWord(w28.tongYinWords[1]) != "too" ||
                w28.explanationUtf8.empty()) {
                std::cerr << "[SmokeTest] FAIL: #02 dict.bin bucket 5 multi-item parsing failed\n";
                return 52;
            }
            if (!m_dict.readWord(67, w67) || w67.jinYiWords.size() != 2 ||
                w67.fanYiWords.size() != 1 ||
                m_dict.resolveRelatedWord(w67.fanYiWords[0]) != "over") {
                std::cerr << "[SmokeTest] FAIL: #02 dict.bin related-word buckets failed\n";
                return 53;
            }
            if (w0.explanationUtf8.find('\n') == std::string::npos) {
                std::cerr << "[SmokeTest] FAIL: #03 dict.bin multiline explanation lost newlines\n";
                return 54;
            }
            std::string phon = m_sysDict.getPhon("book");
            if (phon.size() < 3 || phon.front() != '[' || phon.back() != ']') {
                std::cerr << "[SmokeTest] FAIL: #03 SysDict::getPhon('book') failed: '" << phon << "'\n";
                return 55;
            }
            auto foundBookIds = m_dict.findWordIds("book");
            int bookAz = m_dict.findFirstAZIndexOfWord("book");
            if (m_dict.totalWordCount() != 4195 || m_dict.azIndexTable().size() != 4195 ||
                foundBookIds.empty() || bookAz < 0 ||
                m_dict.getAZWordId(static_cast<size_t>(bookAz)) != foundBookIds.front() ||
                m_dict.readMainWord(foundBookIds.front()) != "book") {
                std::cerr << "[SmokeTest] FAIL: #04 dict.bin A-Z index table check failed\n";
                return 56;
            }
            if (!m_sysDict.isNkbLoaded() || !m_sysDict.isRealMp3Loaded() || !m_sysDict.isLongmanIndexLoaded() ||
                !m_sysDict.canSound("book")) {
                std::cerr << "[SmokeTest] FAIL: #05 SysDict pronunciation init/lookup failed\n";
                return 57;
            }
            auto mp3 = m_sysDict.loadWordMp3("book");
            if (mp3.size() <= 1000) {
                std::cerr << "[SmokeTest] FAIL: #05 realmp3_Sound.bin failed to extract 'book' MP3\n";
                return 57;
            }
            if (m_audioReady) {
                SDL_RWops* rw = SDL_RWFromConstMem(mp3.data(), static_cast<int>(mp3.size()));
                Mix_Chunk* chk = rw ? Mix_LoadWAV_RW(rw, 1) : nullptr;
                if (!chk) {
                    std::cerr << "[SmokeTest] FAIL: #05 Mix_LoadWAV_RW failed to decode 'book' MP3: "
                              << Mix_GetError() << "\n";
                    return 57;
                }
                Mix_FreeChunk(chk);
            } else if (mp3[0] != 0xFFu) {
                std::cerr << "[SmokeTest] FAIL: #05 extracted 'book' MP3 missing MPEG sync header\n";
                return 57;
            }
        }

        for (uint32_t nsrId : {0x0Cu, 0x0Du, 0x0Eu, 0x0Fu, 0x2Eu, 0x38u, 0x3Cu, 0x8Cu, 0x95u,
                               0x98u, 0x99u, 0x9Au, 0x9Bu, 0x9Cu, 0x9Du, 0x9Eu, 0xA0u, 0xA3u, 0xA8u}) {
            if (nsrId >= m_nsrPack.entryCount() ||
                !loadTextureFromMemory("smoke_nsr:" + std::to_string(nsrId), m_nsrPack.getEntryBytes(nsrId))) {
                std::cerr << "[SmokeTest] FAIL: nsr_res.dat entry failed to load id=" << nsrId << "\n";
                return 58;
            }
        }
        for (const char* uiRel : {"icons/balance/frame.png", "icons/Musician/bg.png", "icons/Drum/DrumBG.png",
                                  "icons/line/_line.png", "icons/eraser/backdrop.png", "icons/basket/baseball_back.png",
                                  "icons/baseball/baseball_back.png", "icons/comm_help_back.png",
                                  "icons/portrait/pet1_level_1.png"}) {
            if (!loadTextureFile(uiRel)) {
                std::cerr << "[SmokeTest] FAIL: Missing or unreadable UI texture: " << uiRel << "\n";
                return 59;
            }
        }

        for (int fid = 3; fid <= 9; ++fid) {
            const int potBefore = m_petPotential;
            const int expBefore = m_petExp;
            if (!openMiniGameVenue(fid) || m_hudOverlay != HudOverlay::MiniGame) {
                std::cerr << "[SmokeTest] FAIL: Failed to open mini-game venue functionId=" << fid << "\n";
                return 51;
            }
            if (fid >= 7) {
                if (m_miniGames.stage() != MiniGameStage::SelectGrade) {
                    std::cerr << "[SmokeTest] FAIL: School venue functionId=" << fid << " did not start at SelectGrade\n";
                    return 60;
                }
                render();
                m_miniGames.handleKeyDown(SDLK_RETURN);
                if (m_miniGames.stage() != MiniGameStage::SelectLesson) {
                    std::cerr << "[SmokeTest] FAIL: School venue functionId=" << fid
                              << " did not advance SelectGrade -> SelectLesson\n";
                    return 61;
                }
            } else if (fid >= 3 && fid <= 5) {
                if (m_miniGames.stage() != MiniGameStage::SelectLesson) {
                    std::cerr << "[SmokeTest] FAIL: Arena venue functionId=" << fid << " did not start at SelectLesson\n";
                    return 62;
                }
            }
            render();
            if (!m_miniGames.startSelectedLessonForTest() || m_miniGames.stage() != MiniGameStage::Playing) {
                std::cerr << "[SmokeTest] FAIL: Failed to start mini-game venue functionId=" << fid << "\n";
                return 52;
            }
            // #07: Lesson 0 has 6 words; verify full lesson queue is loaded without 5-word cap
            if (fid == 3 && m_miniGames.totalQuestions() != 6) {
                std::cerr << "[SmokeTest] FAIL: #07 Lesson 0 word queue truncated: got "
                          << m_miniGames.totalQuestions() << ", expected 6\n";
                return 63;
            }
            render();
            if (fid == 3) {
                // #10 & #12: Verify ShotGame option distractors & 3-tier option font sizing
                const auto& opts = m_miniGames.shotOptions();
                if (opts[0].empty() || opts[1].empty() || opts[2].empty() ||
                    opts[0] == opts[1] || opts[0] == opts[2] || opts[1] == opts[2]) {
                    std::cerr << "[SmokeTest] FAIL: #10 ShotGame options missing or duplicate\n";
                    return 68;
                }
                int fsz = m_miniGames.shotOptFontSize();
                if (fsz != 24 && fsz != 16 && fsz != 12) {
                    std::cerr << "[SmokeTest] FAIL: #12 ShotGame invalid option font size=" << fsz << "\n";
                    return 69;
                }
            }
            if (fid == 4) {
                // #13 & #14: Verify SwimGame English blanked example & non-reshuffling 8-button rule
                const std::string& disp = m_miniGames.swimDisplayExample();
                if (disp.find("\xE2\x96\xA0") == std::string::npos) {
                    std::cerr << "[SmokeTest] FAIL: #13 SwimGame display missing blank block ■\n";
                    return 70;
                }
                const std::string& tw = m_miniGames.swimTargetWord();
                if (tw.size() >= 2) {
                    auto btnsBefore = m_miniGames.swimButtons();
                    char firstCh = static_cast<char>(std::tolower(static_cast<unsigned char>(tw[0])));
                    m_miniGames.handleKeyDown(static_cast<SDL_Keycode>(SDLK_a + (firstCh - 'a')));
                    auto btnsAfter = m_miniGames.swimButtons();
                    if (btnsBefore != btnsAfter) {
                        std::cerr << "[SmokeTest] FAIL: #14 SwimGame reshuffled buttons when next char already present\n";
                        return 71;
                    }
                }
            }
            if (fid == 5) {
                // #16 & #17: Verify BalanceGame 16-frame intro, progress scroll, and case/punctuation tile smear-erase
                if (m_miniGames.balanceState() != 0 || m_miniGames.balanceBgBaseScrollX() != 0) {
                    std::cerr << "[SmokeTest] FAIL: #16 BalanceGame did not start in 16-frame intro (state=0, scroll=0)\n";
                    return 76;
                }
                if (MiniGameManager::balanceTilePathForTest('A') != "icons/balance/big/a.png" ||
                    MiniGameManager::balanceTilePathForTest('a') != "icons/balance/small/a.png" ||
                    MiniGameManager::balanceTilePathForTest('-') != "icons/balance/small/_-_.png") {
                    std::cerr << "[SmokeTest] FAIL: #17 BalanceGame tile path mapping mismatch\n";
                    return 77;
                }
                for (int s = 0; s < 16; ++s) update(0.1);
                if (m_miniGames.balanceState() != 1) {
                    std::cerr << "[SmokeTest] FAIL: #16 BalanceGame did not transition to state 1 after 16 intro ticks\n";
                    return 78;
                }
                size_t tilesBefore = m_miniGames.balanceTiles().size();
                m_miniGames.handleMouseDown(32, 185);
                m_miniGames.handleMouseMove(40, 188);
                m_miniGames.handleMouseUp(40, 188);
                if (m_miniGames.balanceTiles().size() + 1 != tilesBefore) {
                    std::cerr << "[SmokeTest] FAIL: #17 BalanceGame drag-erase did not erase tile on mouseUp\n";
                    return 79;
                }
            }
            if (fid == 7) {
                // #18 & #19: Verify Piano .ti key placement, related-word chaining, and replay modes
                m_miniGames.forceSchoolSubModeForTest(SchoolSubMode::Piano);
                m_miniGames.startSelectedLessonForTest();
                render();
                if (m_miniGames.musicTimeInfo().empty() || m_miniGames.musicCursor() < 0) {
                    std::cerr << "[SmokeTest] FAIL: #18 Piano did not load .ti chart or cursor\n";
                    return 80;
                }
                int expectedSlot = std::clamp(m_miniGames.musicTimeInfo()[0].value - 1, 0, 7);
                char expectedCh = static_cast<char>(std::tolower(static_cast<unsigned char>(m_miniGames.currentTargetAlpha()[0])));
                char keyChar = static_cast<char>(std::tolower(static_cast<unsigned char>(m_miniGames.musicKeys()[static_cast<size_t>(expectedSlot)])));
                if (keyChar != expectedCh) {
                    std::cerr << "[SmokeTest] FAIL: #18 Piano key placement did not match .ti value-1\n";
                    return 81;
                }
                // Verify lower part of piano key (y=229, inside [174, 238)) responds on mouseDown
                static constexpr int kSmokePianoKeyX[8] = {43, 73, 102, 130, 158, 188, 217, 246};
                int wrongSlot = (expectedSlot + 1) % 8;
                m_miniGames.handleMouseDown(kSmokePianoKeyX[wrongSlot] + 10, 229);
                m_miniGames.handleMouseUp(kSmokePianoKeyX[wrongSlot] + 10, 229);
                while (m_miniGames.musicCursor() >= 0 && m_miniGames.musicReplayMode() == 0) {
                    bool pressed = false;
                    for (int k = 0; k < 8; ++k) {
                        if (m_miniGames.musicKeys()[static_cast<size_t>(k)] != '\0') {
                            m_miniGames.handleKeyDown(static_cast<SDL_Keycode>(SDLK_1 + k));
                            pressed = true;
                            break;
                        }
                    }
                    if (!pressed) break;
                }
                if (m_miniGames.musicReplayMode() != 2) {
                    std::cerr << "[SmokeTest] FAIL: #19 Piano mistake did not enter manual timeline replay (mode=2)\n";
                    return 82;
                }
                for (int s = 0; s < 1200 && m_miniGames.musicReplayMode() == 2; ++s) {
                    update(0.02);
                }
                if (!m_miniGames.inExciseResult()) {
                    std::cerr << "[SmokeTest] FAIL: #19 Piano manual replay did not finish into ExciseResult\n";
                    return 83;
                }
                m_miniGames.handleKeyDown(SDLK_r); // Redo

                // #20 & #21: Verify Drum English example + 4 blanks + DrumMusic.ti roll + 4-tier judge
                m_miniGames.forceSchoolSubModeForTest(SchoolSubMode::Drum);
                m_miniGames.startSelectedLessonForTest();
                render();
                if (m_miniGames.drumExample().empty() || m_miniGames.drumBlankCount() < 1 ||
                    m_miniGames.drumBlankCount() > 4 || m_miniGames.drumNoteCount() == 0) {
                    std::cerr << "[SmokeTest] FAIL: #20/#21 Drum example, blanks, or .ti notes invalid\n";
                    return 84;
                }
                int blanksBefore = m_miniGames.drumBlankCount();
                m_miniGames.handleMouseDown(150, 200);
                m_miniGames.handleMouseUp(150, 200);
                if (m_miniGames.drumBlankCount() != blanksBefore - 1) {
                    std::cerr << "[SmokeTest] FAIL: #21 Drum click did not fill next blank slot\n";
                    return 85;
                }
            }
            if (fid == 8) {
                // #22 & #23: Verify Line 3x3/4x4/5x5 distractor-filled grid + drag/preview/1000ms result
                m_miniGames.forceSchoolSubModeForTest(SchoolSubMode::Line);
                m_miniGames.startSelectedLessonForTest();
                render();
                int len = static_cast<int>(m_miniGames.currentTargetAlpha().size());
                int expectedN = (len < 8) ? 3 : (len < 15 ? 4 : 5);
                if (m_miniGames.lineGridN() != expectedN ||
                    m_miniGames.lineCellCount() != static_cast<size_t>(expectedN * expectedN) ||
                    !m_miniGames.isLineSnakeValidForTest()) {
                    std::cerr << "[SmokeTest] FAIL: #22 Line grid size or snake path mismatch\n";
                    return 87;
                }
                if (m_miniGames.currentTargetAlpha().size() > 1) {
                    m_miniGames.handleMouseDown(165, 80);
                    m_miniGames.handleMouseUp(165, 80);
                    if (m_miniGames.lineJudge() != 0) {
                        std::cerr << "[SmokeTest] FAIL: #23 Line single-click unexpectedly judged\n";
                        return 88;
                    }
                }
                m_miniGames.handleMouseDown(165, 80);
                m_miniGames.handleMouseMove(215, 80);
                m_miniGames.handleMouseUp(215, 80);
                if (m_miniGames.lineJudge() == 0) {
                    std::cerr << "[SmokeTest] FAIL: #23 Line mouseUp did not judge stroke\n";
                    return 88;
                }
                update(1.05);
                if (!m_miniGames.inExciseResult()) {
                    std::cerr << "[SmokeTest] FAIL: #23 Line did not enter ExciseResult after 1000ms\n";
                    return 89;
                }

                // #24: Verify Eraser 1..2 distractors, tile paths, dx^2+dy^2>25 smear-erase, 200ms/2000ms timers
                m_miniGames.forceSchoolSubModeForTest(SchoolSubMode::Eraser);
                m_miniGames.startSelectedLessonForTest();
                render();
                if (MiniGameManager::eraserTilePathForTest('A') != "icons/eraser/word/big/a.png" ||
                    MiniGameManager::eraserTilePathForTest('a') != "icons/eraser/word/small/a.png") {
                    std::cerr << "[SmokeTest] FAIL: #24 Eraser tile asset path mismatch\n";
                    return 90;
                }
                size_t extraTiles = m_miniGames.eraserTiles().size() - m_miniGames.eraserTargetWord().size();
                if (extraTiles < 1 || extraTiles > 2) {
                    std::cerr << "[SmokeTest] FAIL: #24 Eraser distractor count expected 1..2, got "
                              << extraTiles << "\n";
                    return 91;
                }
                size_t beforeShort = m_miniGames.eraserTiles().size();
                m_miniGames.handleMouseDown(35, 170);
                m_miniGames.handleMouseMove(38, 170);
                m_miniGames.handleMouseUp(38, 170);
                if (m_miniGames.eraserTiles().size() != beforeShort) {
                    std::cerr << "[SmokeTest] FAIL: #24 Eraser short drag (<=25) unexpectedly erased tile\n";
                    return 92;
                }
                for (size_t e = 0; e < extraTiles; ++e) {
                    m_miniGames.handleMouseDown(35, 170);
                    m_miniGames.handleMouseMove(50, 170);
                    m_miniGames.handleMouseMove(36, 170);
                    m_miniGames.handleMouseUp(36, 170);
                }
                if (m_miniGames.eraserJudgePhase() != 1) {
                    std::cerr << "[SmokeTest] FAIL: #24 Eraser did not enter judge phase 1 after erasing distractors\n";
                    return 93;
                }
                update(0.25);
                if (m_miniGames.eraserJudgePhase() != 2) {
                    std::cerr << "[SmokeTest] FAIL: #24 Eraser did not show check/cross after 200ms\n";
                    return 94;
                }
                update(1.85);
                if (!m_miniGames.inExciseResult()) {
                    std::cerr << "[SmokeTest] FAIL: #24 Eraser did not enter ExciseResult after 2000ms\n";
                    return 95;
                }
                m_miniGames.triggerExcisePopupForTest(false);
                m_miniGames.handleKeyDown(SDLK_r);
            }
            if (fid == 9) {
                // #25 & #26: Verify Basket 1/2/3 blanks, 4 bands, bottom ball rect, state=3 retry/skip
                if (MiniGameManager::basketMoveStopPositionForTest(130) != 0 ||
                    MiniGameManager::basketMoveStopPositionForTest(160) != 1 ||
                    MiniGameManager::basketMoveStopPositionForTest(185) != 2 ||
                    MiniGameManager::basketMoveStopPositionForTest(215) != 3) {
                    std::cerr << "[SmokeTest] FAIL: #26 Basket 4-band stop intervals mismatch\n";
                    return 96;
                }
                m_miniGames.forceSchoolSubModeForTest(SchoolSubMode::Basket);
                m_miniGames.startSelectedLessonForTest();
                render();
                int blen = static_cast<int>(m_miniGames.currentTargetAlpha().size());
                size_t expBlanks = (blen < 6) ? 1 : (blen < 11 ? 2 : 3);
                if (m_miniGames.basketBlankCount() != expBlanks) {
                    std::cerr << "[SmokeTest] FAIL: #25 Basket blank count mismatch\n";
                    return 97;
                }
                // Click outside bottom basketball icon should not shoot
                m_miniGames.handleMouseDown(50, 150);
                m_miniGames.handleMouseUp(50, 150);
                if (m_miniGames.basketState() != 0) {
                    std::cerr << "[SmokeTest] FAIL: #26 Basket shot outside basketball icon rect\n";
                    return 98;
                }
                // Time cursor into a guaranteed miss band and click inside basketball icon (125..152, 205..237)
                int safeSafety = 0;
                while (MiniGameManager::basketMoveStopPositionForTest(m_miniGames.basketMoveY()) ==
                           m_miniGames.basketCorrectChoice() &&
                       safeSafety++ < 100) {
                    update(0.03);
                }
                m_miniGames.handleMouseDown(138, 220);
                m_miniGames.handleMouseUp(138, 220);
                if (m_miniGames.basketState() != 1) {
                    std::cerr << "[SmokeTest] FAIL: #26 Basket did not shoot on basketball icon click\n";
                    return 99;
                }
                for (int s = 0; s < 150 && !m_miniGames.inExciseResult(); ++s) {
                    update(0.03);
                }
                if (!m_miniGames.inExciseResult()) {
                    std::cerr << "[SmokeTest] FAIL: #26 Basket miss did not enter ExciseResult\n";
                    return 100;
                }
                m_miniGames.handleKeyDown(SDLK_r);
                if (m_miniGames.basketState() != 20) {
                    std::cerr << "[SmokeTest] FAIL: #26 Basket redo did not reset to ReadyGo (state=20)\n";
                    return 101;
                }
                m_miniGames.handleKeyDown(SDLK_SPACE);
                if (m_miniGames.basketState() != 0) {
                    std::cerr << "[SmokeTest] FAIL: #26 Basket ReadyGo SPACE did not enter aiming (state=0)\n";
                    return 101;
                }

                // #27: Verify Baseball 1..3 consecutive cut & 10-lane ray aiming + flight
                m_miniGames.forceSchoolSubModeForTest(SchoolSubMode::Baseball);
                m_miniGames.startSelectedLessonForTest();
                render();
                int blen2 = static_cast<int>(m_miniGames.currentTargetAlpha().size());
                size_t expCut = (blen2 <= 10) ? 1 : (blen2 == 11 ? 2 : 3);
                if (m_miniGames.baseCutChunk().size() != expCut ||
                    MiniGameManager::baseAimLaneForTest(158, 215) != -1 ||
                    MiniGameManager::baseAimLaneForTest(158, 140) < 0) {
                    std::cerr << "[SmokeTest] FAIL: #27 Baseball cut length or ray formula mismatch\n";
                    return 102;
                }
                m_miniGames.handleMouseDown(158, 60);
                m_miniGames.handleMouseUp(158, 60);
                if (m_miniGames.baseState() != 1) {
                    std::cerr << "[SmokeTest] FAIL: #27 Baseball header click unexpectedly fired ball\n";
                    return 103;
                }
                m_miniGames.handleMouseMove(158, 140);
                if (m_miniGames.baseAimLane() < 0 || m_miniGames.baseAimLane() > 9) {
                    std::cerr << "[SmokeTest] FAIL: #27 Baseball aiming did not compute valid lane\n";
                    return 103;
                }
                m_miniGames.handleMouseDown(158, 140);
                m_miniGames.handleMouseUp(158, 140);
                if (m_miniGames.baseState() != 3) {
                    std::cerr << "[SmokeTest] FAIL: #27 Baseball release did not start flight (state=3)\n";
                    return 104;
                }
                for (int s = 0; s < 200 && !m_miniGames.inExciseResult(); ++s) {
                    update(0.025);
                }
                if (!m_miniGames.inExciseResult()) {
                    std::cerr << "[SmokeTest] FAIL: #27 Baseball flight did not complete to ExciseResult\n";
                    return 105;
                }
                m_miniGames.triggerExcisePopupForTest(false);
                m_miniGames.handleKeyDown(SDLK_r);
            }
            if (fid != 6) {
                if (!m_miniGames.submitTestAnswer() || m_miniGames.score() <= 0 || m_miniGames.correctCount() < 1) {
                    std::cerr << "[SmokeTest] FAIL: Failed to answer round 0 for venue functionId=" << fid << "\n";
                    return 53;
                }
                if (fid == 3 && m_miniGames.shotState() != 2) {
                    std::cerr << "[SmokeTest] FAIL: #11 ShotGame did not enter state 2 after answer\n";
                    return 72;
                }
                if (fid == 4 && m_miniGames.swimState() != 2) {
                    std::cerr << "[SmokeTest] FAIL: #15 SwimGame did not enter state 2 after answer\n";
                    return 73;
                }
                render();
                if (fid == 3) {
                    for (int s = 0; s < 5; ++s) update(0.1);
                    if (m_miniGames.currentQuestionIndex() != 0 || m_miniGames.shotState() != 2) {
                        std::cerr << "[SmokeTest] FAIL: #11 ShotGame skipped state 2 bullet flight early\n";
                        return 74;
                    }
                    for (int s = 0; s < 5; ++s) update(0.1);
                } else if (fid == 4) {
                    for (int s = 0; s < 10; ++s) update(0.1);
                    if (m_miniGames.currentQuestionIndex() != 0 || m_miniGames.swimState() != 2) {
                        std::cerr << "[SmokeTest] FAIL: #15 SwimGame skipped 20-frame state 2 sprint early\n";
                        return 75;
                    }
                    for (int s = 0; s < 10; ++s) update(0.1);
                } else if (fid == 5) {
                    for (int s = 0; s < 15; ++s) update(0.1);
                } else {
                    for (int s = 0; s < 10; ++s) update(0.1);
                }
                if (m_miniGames.currentQuestionIndex() != 1) {
                    std::cerr << "[SmokeTest] FAIL: Venue functionId=" << fid << " did not advance to question 1\n";
                    return 54;
                }
                if (fid == 5 && m_miniGames.balanceBgBaseScrollX() != 79) {
                    std::cerr << "[SmokeTest] FAIL: #16 BalanceGame question 1 scroll base expected 79, got "
                              << m_miniGames.balanceBgBaseScrollX() << "\n";
                    return 86;
                }
                if (fid == 3) {
                    int scaleBefore = m_scale;
                    handleKeyAction(m_keymap.mapKeycode(SDLK_1), SDLK_1, dummyRun);
                    if (m_scale != scaleBefore) {
                        std::cerr << "[SmokeTest] FAIL: Key SDLK_1 resized window during MiniGame instead of answering\n";
                        return 55;
                    }
                    render();
                    for (int s = 0; s < 10; ++s) update(0.1);
                    while (m_miniGames.stage() == MiniGameStage::Playing) {
                        m_miniGames.submitTestAnswer();
                        for (int s = 0; s < 10; ++s) update(0.1);
                    }
                    if (m_miniGames.stage() != MiniGameStage::Result) {
                        std::cerr << "[SmokeTest] FAIL: ShotGame did not transition to Result stage\n";
                        return 56;
                    }
                    // #09: Arena awards gold & potential points (not exp) using LsrFile formulas
                    if (m_miniGames.lastGoldEarned() != m_miniGames.correctCount() * 10 ||
                        m_miniGames.lastPotentialEarned() != m_miniGames.correctCount() ||
                        m_miniGames.lastExpEarned() != 0 ||
                        m_petPotential != potBefore + m_miniGames.correctCount() ||
                        m_petExp != expBefore) {
                        std::cerr << "[SmokeTest] FAIL: #09 Arena reward/potential settlement mismatch\n";
                        return 64;
                    }
                    render();
                }
                if (fid == 7) {
                    // #08: ExciseResult WordCard close auto-redo on wrong, auto-next on right
                    int qBefore = m_miniGames.currentQuestionIndex();
                    m_miniGames.triggerExcisePopupForTest(false);
                    m_miniGames.openWordCardFromExciseForTest();
                    m_miniGames.closeWordCardFromExciseForTest();
                    if (m_miniGames.inExciseResult() || m_miniGames.currentQuestionIndex() != qBefore) {
                        std::cerr << "[SmokeTest] FAIL: #08 WordCard close on wrong answer did not auto-redo\n";
                        return 65;
                    }
                    m_miniGames.triggerExcisePopupForTest(true);
                    m_miniGames.openWordCardFromExciseForTest();
                    m_miniGames.closeWordCardFromExciseForTest();
                    if (m_miniGames.inExciseResult() || m_miniGames.currentQuestionIndex() != qBefore + 1) {
                        std::cerr << "[SmokeTest] FAIL: #08 WordCard close on right answer did not auto-advance\n";
                        return 66;
                    }
                }
            }
            closeActiveOverlay();
            if (m_hudOverlay != HudOverlay::None) {
                std::cerr << "[SmokeTest] FAIL: MiniGame closeActiveOverlay failed\n";
                return 57;
            }
        }
        // #09: Verify dict.bin 5-byte reward tables & School LsrFile exp/practiceNum update
        {
            const auto& g0 = m_dict.grades()[0].lessons[0].rewardTable;
            const auto& g1 = m_dict.grades()[1].lessons[0].rewardTable;
            if (g0 != std::array<uint8_t, 5>{10, 10, 10, 10, 10} ||
                g1 != std::array<uint8_t, 5>{10, 20, 30, 40, 50}) {
                std::cerr << "[SmokeTest] FAIL: #09 dict.bin lesson rewardTable mismatch\n";
                return 67;
            }
        }

        // #28 ~ #32 verification
        {
            // #28: School Record Up/Down tab cycling, [学园成绩] help.txt section, and incSchoolWordNum
            if (!openMiniGameVenue(7) || !m_miniGames.startSelectedLessonForTest()) {
                std::cerr << "[SmokeTest] FAIL: #28 failed to start MusicGame\n";
                return 87;
            }
            m_miniGames.submitTestAnswer();
            m_miniGames.handleKeyDown(SDLK_ESCAPE);
            if (m_miniGames.stage() != MiniGameStage::Result || m_miniGames.resultTab() != 0) {
                std::cerr << "[SmokeTest] FAIL: #28 School Result did not open on tab 0\n";
                return 88;
            }
            m_miniGames.handleKeyDown(SDLK_DOWN);
            if (m_miniGames.resultTab() != 1) {
                std::cerr << "[SmokeTest] FAIL: #28 School Result SDLK_DOWN did not switch tab 0->1\n";
                return 88;
            }
            m_miniGames.handleKeyDown(SDLK_UP);
            m_miniGames.handleKeyDown(SDLK_UP);
            if (m_miniGames.resultTab() != 4) {
                std::cerr << "[SmokeTest] FAIL: #28 School Result SDLK_UP did not wrap 0->4\n";
                return 88;
            }
            m_miniGames.handleMouseUp(275, 15);
            if (!m_miniGames.inHelp() ||
                m_miniGames.currentHelpTextForTest().find("过关单词") == std::string::npos) {
                std::cerr << "[SmokeTest] FAIL: #28 School Result help button did not load [学园成绩] from help.txt\n";
                return 89;
            }
            m_miniGames.handleMouseUp(100, 100);
            if (!m_miniGames.inHelp()) {
                std::cerr << "[SmokeTest] FAIL: #50 T_help closed on random body click\n";
                return 89;
            }
            m_miniGames.handleMouseUp(295, 15);
            if (m_miniGames.inHelp()) {
                std::cerr << "[SmokeTest] FAIL: #28/#50 School Result help did not close via X button\n";
                return 89;
            }
            render();
            if (m_schoolWordNum <= 0) {
                std::cerr << "[SmokeTest] FAIL: #28 School Result did not increment schoolWordNum\n";
                return 89;
            }
            closeActiveOverlay();

            // #29: NsrFile::cal_best_score exact thresholds + incContestWordNum from Arena
            if (MiniGameManager::calBestScoreForTest(4, 5) != 4 ||
                MiniGameManager::calBestScoreForTest(2, 5) != 5 ||
                MiniGameManager::calBestScoreForTest(8, 10) != 3 ||
                MiniGameManager::calBestScoreForTest(6, 10) != 4 ||
                MiniGameManager::calBestScoreForTest(14, 15) != 2 ||
                MiniGameManager::calBestScoreForTest(18, 20) != 1 ||
                MiniGameManager::calBestScoreForTest(16, 20) != 2 ||
                MiniGameManager::calBestScoreForTest(12, 20) != 3 ||
                MiniGameManager::calBestScoreForTest(8, 20) != 4 ||
                MiniGameManager::calBestScoreForTest(7, 20) != 5 ||
                m_contestWordNum <= 0) {
                std::cerr << "[SmokeTest] FAIL: #29 cal_best_score or contestWordNum check failed\n";
                return 90;
            }

            // #30: Honor Room shelf pagination, pixmap hit-testing, direct item switching, popup close
            const int savedContestWords = m_contestWordNum;
            const int savedSchoolWords = m_schoolWordNum;
            m_contestWordNum = 2000; // 4 cups
            m_schoolWordNum = 800;   // 4 medals
            if (!openMiniGameVenue(6) || m_miniGames.venue() != VenueKind::HornorRoom) {
                std::cerr << "[SmokeTest] FAIL: #30 failed to open HornorRoom\n";
                return 91;
            }
            render();
            m_miniGames.handleMouseUp(285, 220);
            if (m_miniGames.honorPage() != 1) {
                std::cerr << "[SmokeTest] FAIL: #30 HornorRoom forward button did not advance page\n";
                return 91;
            }
            m_miniGames.handleMouseUp(255, 220);
            if (m_miniGames.honorPage() != 0) {
                std::cerr << "[SmokeTest] FAIL: #30 HornorRoom back button did not rewind page\n";
                return 91;
            }
            m_miniGames.handleMouseUp(126, 107);
            if (m_miniGames.honorDetailIsCup() != 1 || m_miniGames.honorDetailIdx() != 0) {
                std::cerr << "[SmokeTest] FAIL: #30 clicking cup 0 did not open HornorRoomItemWnd\n";
                return 91;
            }
            render();
            m_miniGames.handleMouseUp(126, 178);
            if (m_miniGames.honorDetailIsCup() != 0 || m_miniGames.honorDetailIdx() != 0) {
                std::cerr << "[SmokeTest] FAIL: #30 clicking medal 0 while popup open did not switch item directly\n";
                return 91;
            }
            m_miniGames.handleMouseUp(100, 40);
            if (m_miniGames.honorDetailIsCup() != -1) {
                std::cerr << "[SmokeTest] FAIL: #30 clicking popup did not close HornorRoomItemWnd\n";
                return 91;
            }
            closeActiveOverlay();
            m_contestWordNum = savedContestWords;
            m_schoolWordNum = savedSchoolWords;

            // #31: Overworld Map: judgeMapOrientation, visible ItemType 5 obstacle vs ItemType 7 non-blocking, 5px walk
            if (judgeMapOrientation(-20.0, 5.0) != 2 || judgeMapOrientation(20.0, 5.0) != 3 ||
                judgeMapOrientation(5.0, -20.0) != 1 || judgeMapOrientation(5.0, 20.0) != 0) {
                std::cerr << "[SmokeTest] FAIL: #31 judgeMapOrientation mismatch\n";
                return 92;
            }
            if (std::fmod(moved, 5.0) > 0.01) {
                std::cerr << "[SmokeTest] FAIL: #31 SmoothWalk_300ms not aligned to 5px steps (moved=" << moved << ")\n";
                return 92;
            }
            enterMap(18);
            for (const auto& dec : m_mapNpcs) {
                if (dec.itemType == 7 && isWalkableTile(dec.posX, dec.posY) != m_map.isWalkable(dec.posX, dec.posY)) {
                    std::cerr << "[SmokeTest] FAIL: #31 ItemType 7 decoration unexpectedly altered walkability\n";
                    return 93;
                }
            }
            enterMap(2, 23, 10);
            if (isWalkableTile(21, 7)) {
                std::cerr << "[SmokeTest] FAIL: #31 visible ItemType 5 NPC on Map 2 (21,7) did not block tile\n";
                return 93;
            }
            {
                int npcCamX = 0, npcCamY = 0;
                getCameraOrigin(npcCamX, npcCamY);
                bool runFlag = true;
                handleMouseUp(21 * m_map.gridWidth + 10 - npcCamX, 7 * m_map.gridHeight + 10 - npcCamY, runFlag);
                for (int s = 0; s < 300 && m_hudOverlay != HudOverlay::NpcDialog; ++s) {
                    update(0.05);
                }
                if (m_hudOverlay != HudOverlay::NpcDialog) {
                    std::cerr << "[SmokeTest] FAIL: #31 Map 2 NPC walk did not open NpcDialog\n";
                    return 94;
                }
                closeActiveOverlay();
            }

            // #32: Home 3-segment orthogonal 6px/step road_data_generate via corridor Y=195
            auto homeRoad = generateHomeRoad(55, 175, 240, 175);
            bool sawCorridor195 = false;
            int prevHx = 55, prevHy = 175;
            for (const auto& pt : homeRoad) {
                int sdx = pt.first - prevHx;
                int sdy = pt.second - prevHy;
                if ((sdx != 0 && sdy != 0) || std::abs(sdx) > 6 || std::abs(sdy) > 6) {
                    std::cerr << "[SmokeTest] FAIL: #32 generateHomeRoad step not 6px orthogonal ("
                              << sdx << "," << sdy << ")\n";
                    return 95;
                }
                if (pt.second == 195) sawCorridor195 = true;
                prevHx = pt.first;
                prevHy = pt.second;
            }
            if (!sawCorridor195 || prevHx != 240 || prevHy != 175) {
                std::cerr << "[SmokeTest] FAIL: #32 generateHomeRoad did not route through corridor Y=195\n";
                return 95;
            }

            // #33-#35: Verify New-Game Wizard + Save/Load round-trip + NWF slide decoding & MailHint
            {
                const std::string testSave = m_opts.rootDir + "/save/_smoke_tmp";
                SaveManager::deleteAllSaveFiles(testSave);
                PetSaveData newPet = SaveManager::initNewPet(2, m_opts.rootDir + "/assets/pe");
                if (newPet.petId != 2 || newPet.vocation != 1 || newPet.nicknameUtf8 != "嘟嘟卡" ||
                    newPet.money != 200 || newPet.exp != 100 || newPet.maxEnergy != 145) {
                    std::cerr << "[SmokeTest] FAIL: #33 initNewPet mismatch\n";
                    return 96;
                }
                if (!SaveManager::savePetData(testSave, newPet)) {
                    std::cerr << "[SmokeTest] FAIL: #34 savePetData failed\n";
                    return 97;
                }
                PetSaveData loadedPet;
                if (!SaveManager::loadPetData(testSave, loadedPet) || loadedPet.nicknameUtf8 != "嘟嘟卡" ||
                    loadedPet.money != 200 || loadedPet.maxEnergy != 145) {
                    std::cerr << "[SmokeTest] FAIL: #34 loadPetData round-trip mismatch\n";
                    return 97;
                }
                NsrState nsrOut;
                NsrState nsrIn;
                nsrIn.contestWordNum = 123;
                nsrIn.schoolWordNum = 456;
                if (!SaveManager::saveNsrFile(testSave, nsrIn) || !SaveManager::loadNsrFile(testSave, nsrOut) ||
                    nsrOut.contestWordNum != 123 || nsrOut.schoolWordNum != 456) {
                    std::cerr << "[SmokeTest] FAIL: #34 NsrFile round-trip mismatch\n";
                    return 97;
                }
                std::unordered_map<uint32_t, LsrWordState> lsrIn;
                LsrWordState ws;
                ws.year = 2026; ws.month = 11; ws.day = 24; ws.secOfDay = 3600;
                ws.practiceNum = 2; ws.reviewStage = 1; ws.potentialPoints = 0;
                lsrIn[42] = ws;
                std::unordered_map<uint32_t, LsrWordState> lsrOut;
                if (!SaveManager::saveLsrFile(testSave, 100, lsrIn) ||
                    !SaveManager::loadLsrFile(testSave, 100, lsrOut) ||
                    lsrOut.find(42) == lsrOut.end() || lsrOut[42].practiceNum != 2 || lsrOut[42].potentialPoints != 0) {
                    std::cerr << "[SmokeTest] FAIL: #34 LsrFile round-trip mismatch\n";
                    return 97;
                }
                std::vector<ResSaveEntry> resOut;
                if (!SaveManager::loadResData(testSave, m_opts.rootDir + "/assets/pe", 2, resOut) || resOut.size() != 5) {
                    std::cerr << "[SmokeTest] FAIL: #34 default loadResData mismatch\n";
                    return 97;
                }
                TaskDatabase tdb;
                tdb.open(testSave);
                tdb.setKeyValue("task0_hint0", "宠物之家帮助");
                tdb.save(testSave);
                TaskDatabase tdb2;
                tdb2.open(testSave);
                if (tdb2.queryValue("task0_hint0") != "宠物之家帮助") {
                    std::cerr << "[SmokeTest] FAIL: #34 TaskDatabase round-trip mismatch\n";
                    return 97;
                }
                SaveManager::deleteAllSaveFiles(testSave);
                std::error_code ec;
                std::filesystem::remove_all(fsFromUtf8(testSave), ec);
                std::filesystem::remove(fsFromUtf8(m_opts.rootDir + "/save"), ec);

                for (const char* nwfFile : {"宠物之家帮助.nwf", "新手村.nwf", "战斗地图帮助.nwf"}) {
                    if (!startNwf(nwfFile, SceneKind::StartMenu)) {
                        std::cerr << "[SmokeTest] FAIL: #35 failed to open NWF " << nwfFile << "\n";
                        return 98;
                    }
                    if (m_nwfPlayer.pageCount() < 4) {
                        std::cerr << "[SmokeTest] FAIL: #35 unexpected NWF slide count for " << nwfFile << "\n";
                        return 98;
                    }
                    render();
                    finishNwf();
                }
                openCreateTip();
                render();
                m_createSelfPetId = 1;
                m_scene = SceneKind::CreateSelf;
                render();
                m_scene = SceneKind::CreateRecommend;
                render();
                m_scene = SceneKind::PropertyList;
                render();
                m_scene = SceneKind::StartMenu;
            }

            // #36 ~ #39 smoke checks
            {
                bool smokeRunning = true;
                // #36: Evolution stage formulas, walk sprites & shape gallery
                m_petSpecies = 1;
                m_petLevel = 1;
                if (petWalkStage() != 1 || petPortraitStage() != 1) {
                    std::cerr << "[SmokeTest] FAIL: #36 lv1 stage mismatch\n";
                    return 99;
                }
                m_petLevel = 11;
                if (petWalkStage() != 2 || petPortraitStage() != 3) {
                    std::cerr << "[SmokeTest] FAIL: #36 lv11 stage mismatch\n";
                    return 99;
                }
                m_petLevel = 26;
                if (petWalkStage() != 3 || petPortraitStage() != 6) {
                    std::cerr << "[SmokeTest] FAIL: #36 lv26 stage mismatch\n";
                    return 99;
                }
                loadPetSprites(1);
                if (!m_petFrames[0][0]) {
                    std::cerr << "[SmokeTest] FAIL: #36 lv26 walk sprite failed to load\n";
                    return 99;
                }
                enterHome(1, 120, 210);
                m_hudOverlay = HudOverlay::PetStatus;
                m_statusPage = 1;
                render();
                // Click "形态" button (238, 208, 62, 26)
                handleMouseUp(250, 218, smokeRunning);
                if (!m_statusShapeOpen || m_statusShapeIdx != 6) {
                    std::cerr << "[SmokeTest] FAIL: #36 shape gallery did not open at stage 6\n";
                    return 99;
                }
                render();
                handleMouseUp(55, 118, smokeRunning); // prev arrow
                if (m_statusShapeIdx != 5) {
                    std::cerr << "[SmokeTest] FAIL: #36 shape gallery prev arrow failed\n";
                    return 99;
                }
                handleMouseUp(265, 118, smokeRunning); // next arrow
                if (m_statusShapeIdx != 6) {
                    std::cerr << "[SmokeTest] FAIL: #36 shape gallery next arrow failed\n";
                    return 99;
                }
                handleMouseUp(240, 70, smokeRunning); // close shape gallery
                if (m_statusShapeOpen) {
                    std::cerr << "[SmokeTest] FAIL: #36 shape gallery close failed\n";
                    return 99;
                }
                closeActiveOverlay();

                // #37: Offline/Online stat decay & home dialog events
                m_petLevel = 1;
                m_petMaxLevel = 29;
                m_petStrength = 30;
                m_petWisdom = 30;
                m_petAgility = 40;
                m_petHunger = 100;
                m_petMaxHunger = 100;
                m_petCleanness = 100;
                m_petMaxCleanness = 100;
                m_petMood = 80;
                m_petMaxMood = 100;
                m_petDear = 80;
                m_petMaxDear = 100;
                m_petHealth = 80;
                m_petMaxHealth = 100;
                m_petEnergy = 140;
                m_petMaxEnergy = 140;
                applyOfflineDecay(36000); // 10 hours
                if (m_petHunger != 94 || m_petCleanness != 95 || m_petMood != 74 || m_petDear != 78) {
                    std::cerr << "[SmokeTest] FAIL: #37 applyOfflineDecay formula mismatch\n";
                    return 99;
                }
                applyOnlineDecayHours(1);
                if (m_petEnergy >= 140 || m_petHealth != 82) {
                    std::cerr << "[SmokeTest] FAIL: #37 applyOnlineDecayHours mismatch\n";
                    return 99;
                }
                m_petHunger = 5;
                int dlgType = -1;
                std::string dlgText;
                if (!evaluateHomeDialogEvent(dlgType, dlgText) || dlgType != 4 || dlgText.empty()) {
                    std::cerr << "[SmokeTest] FAIL: #37 hunger < 10% dialog_3 check failed\n";
                    return 99;
                }
                m_petHunger = 90;
                m_petHealth = 10;
                if (!evaluateHomeDialogEvent(dlgType, dlgText) || dlgType != 6 || dlgText.empty()) {
                    std::cerr << "[SmokeTest] FAIL: #37 health < 20% dialog_7 check failed\n";
                    return 99;
                }
                m_homeDialogType = dlgType;
                m_homeDialogTextUtf8 = dlgText;
                m_hudOverlay = HudOverlay::HomeDialog;
                render();
                handleMouseUp(20, 185, smokeRunning); // Ignore button
                if (m_hudOverlay != HudOverlay::None) {
                    std::cerr << "[SmokeTest] FAIL: #37 HomeDialog ignore button failed\n";
                    return 99;
                }

                // #38: Upgrade pack, upgrade formula, tips & potential distribution
                if (m_upgradePack.entryCount() != 828) {
                    std::cerr << "[SmokeTest] FAIL: #38 upgrade_pic.dat count != 828\n";
                    return 99;
                }
                if (!loadTextureFromMemory("upgrade_pic:0", m_upgradePack.getEntryBytes(0)) ||
                    !loadTextureFromMemory("upgrade_pic:827", m_upgradePack.getEntryBytes(827))) {
                    std::cerr << "[SmokeTest] FAIL: #38 upgrade_pic.dat frame decode failed\n";
                    return 99;
                }
                m_petLevel = 1;
                m_petExp = 310;
                m_petPotential = 10;
                m_petPotentialUsed = 0;
                checkAndApplyPetUpgrade();
                if (m_upgradeModal != UpgradeModal::ExperienceOkTip) {
                    std::cerr << "[SmokeTest] FAIL: #38 expected ExperienceOkTip\n";
                    return 99;
                }
                render();
                m_upgradeModal = UpgradeModal::None;

                m_petExp = 100;
                m_petPotential = 40;
                checkAndApplyPetUpgrade();
                if (m_upgradeModal != UpgradeModal::PotentialOkTip) {
                    std::cerr << "[SmokeTest] FAIL: #38 expected PotentialOkTip\n";
                    return 99;
                }
                m_upgradeModal = UpgradeModal::None;

                m_petExp = 310;
                m_petPotential = 40;
                if (!checkAndApplyPetUpgrade() || m_petLevel != 2 ||
                    m_upgradeModal != UpgradeModal::Congratulation) {
                    std::cerr << "[SmokeTest] FAIL: #38 expected level 1->2 upgrade\n";
                    return 99;
                }
                render();
                m_upgradeModal = UpgradeModal::None;

                // Page 3 potential point allocation (vocation 2 -> agility +2, str +1, wis +1)
                m_petVocation = 2;
                m_petStrength = 30;
                m_petWisdom = 30;
                m_petAgility = 40;
                m_petPotential = 4;
                m_petPotentialUsed = 0;
                m_hudOverlay = HudOverlay::PetStatus;
                m_statusPage = 3;
                render();
                handleMouseUp(290, 120, smokeRunning); // charm +
                if (m_petAgility != 42 || m_petPotential != 3 || m_petPotentialUsed != 1) {
                    std::cerr << "[SmokeTest] FAIL: #38 charm+ failed\n";
                    return 99;
                }
                handleMouseUp(200, 160, smokeRunning); // auto distribute
                if (m_petPotential != 0 || m_petPotentialUsed != 4 ||
                    m_petStrength != 31 || m_petWisdom != 31 || m_petAgility != 44) {
                    std::cerr << "[SmokeTest] FAIL: #38 auto distribute mismatch\n";
                    return 99;
                }
                closeActiveOverlay();

                // #39: QuickStatusTip in HomeRoom
                m_statusTipAnchorX = 120;
                m_statusTipAnchorY = 180;
                m_hudOverlay = HudOverlay::QuickStatusTip;
                render();
                closeActiveOverlay();
            }
        }

        // 13. Verify #40 ~ #43: question/event tables, Map 5 random monsters, ATB fight, quiz, and Map 6 boss
        bool encSmokeRun = true;
        if (m_fightQuestions.size() < 100 || m_events.size() < 50) {
            std::cerr << "[SmokeTest] FAIL: Expected >=100 fight questions and >=50 events (got "
                      << m_fightQuestions.size() << " / " << m_events.size() << ")\n";
            return 28;
        }
        if (!enterMap(5)) {
            std::cerr << "[SmokeTest] FAIL: Unable to enter Map 5\n";
            return 29;
        }
        if (m_mapMonsters.size() != 10) {
            std::cerr << "[SmokeTest] FAIL: Map 5 expected 10 random monsters (6+4), got "
                      << m_mapMonsters.size() << "\n";
            return 30;
        }
        for (const auto& mon : m_mapMonsters) {
            if (mon.visible || mon.level < m_petLevel) {
                std::cerr << "[SmokeTest] FAIL: Map 5 random monster invalid visibility/level\n";
                return 31;
            }
        }
        int savedStr = m_petStrength, savedAgi = m_petAgility;
        m_petStrength = 200;
        m_petAgility = 200;
        int goldBeforeFight = m_playerGold;
        triggerMonsterEncounter(0);
        if (m_hudOverlay != HudOverlay::BattlePreview || m_encStage != EncounterStage::SelectIntro) {
            std::cerr << "[SmokeTest] FAIL: Map 5 encounter failed to open SelectIntro\n";
            return 32;
        }
        for (int s = 0; s < 10 && m_encStage == EncounterStage::SelectIntro; ++s) {
            handleMouseUp(160, 180, encSmokeRun);
        }
        if (m_encStage != EncounterStage::SelectMenu) {
            std::cerr << "[SmokeTest] FAIL: SelectIntro did not advance to SelectMenu\n";
            return 33;
        }
        render();
        handleMouseUp(m_encSelectRects[1].x + 2, m_encSelectRects[1].y + 2, encSmokeRun);
        if (m_encStage != EncounterStage::Fight) {
            std::cerr << "[SmokeTest] FAIL: Clicking Battle did not enter Fight\n";
            return 34;
        }
        for (int step = 0; step < 200 && m_encStage == EncounterStage::Fight; ++step) {
            if (m_fight.buttonsVisible) handleMouseUp(48, 168, encSmokeRun);
            update(0.45);
        }
        if (m_encStage == EncounterStage::MonsterDie) {
            for (int step = 0; step < 20 && m_encStage == EncounterStage::MonsterDie; ++step) {
                update(0.55);
            }
        }
        if (m_encStage != EncounterStage::PrizeIntro && m_encStage != EncounterStage::PrizeResult &&
            m_encStage != EncounterStage::None) {
            std::cerr << "[SmokeTest] FAIL: Fight did not reach Prize/Finish (stage="
                      << static_cast<int>(m_encStage) << ")\n";
            return 35;
        }
        for (int s = 0; s < 10 && m_hudOverlay == HudOverlay::BattlePreview; ++s) {
            handleMouseUp(160, 180, encSmokeRun);
        }
        if (m_hudOverlay != HudOverlay::None || m_mapMonsters.size() != 9 || m_playerGold <= goldBeforeFight) {
            std::cerr << "[SmokeTest] FAIL: Fight victory did not erase monster or award gold\n";
            return 36;
        }
        m_petStrength = savedStr;
        m_petAgility = savedAgi;

        // Quiz encounter check on second Map 5 monster
        triggerMonsterEncounter(0);
        for (int s = 0; s < 10 && m_encStage == EncounterStage::SelectIntro; ++s) {
            handleMouseUp(160, 180, encSmokeRun);
        }
        render();
        handleMouseUp(m_encSelectRects[0].x + 2, m_encSelectRects[0].y + 2, encSmokeRun);
        if (m_encStage != EncounterStage::AnswerIntro) {
            std::cerr << "[SmokeTest] FAIL: Clicking Answer did not enter AnswerIntro\n";
            return 37;
        }
        for (int s = 0; s < 10 && m_encStage == EncounterStage::AnswerIntro; ++s) {
            handleMouseUp(160, 180, encSmokeRun);
        }
        if (m_encStage != EncounterStage::AnswerChoices) {
            std::cerr << "[SmokeTest] FAIL: AnswerIntro did not enter AnswerChoices\n";
            return 38;
        }
        render();
        int rightIdx = (m_encQuestion.rightAnswer == "[B]") ? 1 : ((m_encQuestion.rightAnswer == "[C]") ? 2 : 0);
        handleMouseUp(m_encAnswerRects[static_cast<size_t>(rightIdx)].x + 2,
                      m_encAnswerRects[static_cast<size_t>(rightIdx)].y + 2, encSmokeRun);
        if (m_encStage != EncounterStage::PrizeIntro) {
            std::cerr << "[SmokeTest] FAIL: Correct quiz answer did not enter PrizeIntro\n";
            return 39;
        }
        for (int s = 0; s < 10 && m_hudOverlay == HudOverlay::BattlePreview; ++s) {
            handleMouseUp(160, 180, encSmokeRun);
        }
        if (m_hudOverlay != HudOverlay::None || m_mapMonsters.size() != 8) {
            std::cerr << "[SmokeTest] FAIL: Quiz victory did not erase monster\n";
            return 40;
        }

        // Map 6 boss SelecAAR == 2 (no runaway) check
        if (!enterMap(6) || m_mapMonsters.empty() || m_mapMonsters[0].selecAAR != 2) {
            std::cerr << "[SmokeTest] FAIL: Map 6 boss SelecAAR != 2\n";
            return 41;
        }
        triggerMonsterEncounter(0);
        if (m_encData.canRunaway) {
            std::cerr << "[SmokeTest] FAIL: Map 6 boss should not allow runaway\n";
            return 42;
        }
        finishEncounter(false);

        // 14. Verify #44 ~ #46: Backpack use/equip/unequip/home-warp, Home decorate move/replace/delete/save, TaskList & NpcDialog pagination
        {
            bool dRun = true;
            // #44a: Consumable food usage & full/veryfull
            m_petLevel = 1;
            m_petMaxHunger = 100;
            m_petHunger = 90;
            addInventoryItem(17563649, 2); // 青苹果 addwhat=6 eff=5
            openBackpack(0, -1);
            if (!useBackpackItem(17563649) || m_petHunger != 95) {
                std::cerr << "[SmokeTest] FAIL: #44 food use did not increase hunger to 95\n";
                return 43;
            }
            m_backpackModal = BackpackModal::None;
            m_petHunger = 100;
            if (useBackpackItem(17563649) || m_backpackModal != BackpackModal::FoodVeryFull) {
                std::cerr << "[SmokeTest] FAIL: #44 food at max hunger did not trigger FoodVeryFull\n";
                return 44;
            }
            m_backpackModal = BackpackModal::None;
            removeInventoryItem(17563649, 1);

            // #44b: Equip + unequip stat bonuses & 5 slots
            m_equippedArms.fill(0);
            int baseAgi = m_petAgility, baseMaxE = m_petMaxEnergy;
            addInventoryItem(17432577, 1); // 绿木架 levellmt=1 charm=2 bloodMax=20
            if (!useBackpackItem(17432577) || m_equippedArms[2] != 17432577 ||
                m_petAgility != baseAgi + 2 || m_petMaxEnergy != baseMaxE + 20) {
                std::cerr << "[SmokeTest] FAIL: #44 equip failed to set slot or apply stats\n";
                return 45;
            }
            render();
            if (!unequipSlot(2) || m_equippedArms[2] != 0 ||
                m_petAgility != baseAgi || m_petMaxEnergy != baseMaxE) {
                std::cerr << "[SmokeTest] FAIL: #44 unequip failed to restore stats\n";
                return 46;
            }
            removeInventoryItem(17432577, 1);

            // #44c: Home-warp item 0x010D0001 from world map -> HomeRoom, and error when already at home
            addInventoryItem(17629185, 1);
            enterMap(2, 24, 19);
            openBackpack(0, -1);
            if (!useBackpackItem(17629185) || m_scene != SceneKind::HomeRoom) {
                std::cerr << "[SmokeTest] FAIL: #44 回家符 failed to warp home from map\n";
                return 47;
            }
            addInventoryItem(17629185, 1);
            openBackpack(0, -1);
            if (useBackpackItem(17629185) || m_backpackModal != BackpackModal::BoxError) {
                std::cerr << "[SmokeTest] FAIL: #44 回家符 at home did not trigger BoxError\n";
                return 48;
            }
            removeInventoryItem(17629185, 1);
            closeActiveOverlay();

            // #45: HomeRoom decorate mode: add, move left/right, delete, replace & save/load round-trip
            m_homeItems = m_defaultHomeItems;
            enterHome(1, 120, 210);
            size_t beforeHomeCnt = m_homeItems.size();
            addInventoryItem(17104907, 1); // 普通挂历 position=1 moved=1
            openBackpack(1, -1);
            if (!useBackpackItem(17104907) || m_homeItems.size() != beforeHomeCnt + 1) {
                std::cerr << "[SmokeTest] FAIL: #45 homeAddDecoration failed\n";
                return 49;
            }
            m_homeTipOpen = false;
            closeActiveOverlay();
            m_homeDecorateMode = true;
            m_homeDecorSelectedIdx = static_cast<int>(m_homeItems.size()) - 1;
            int addedX = m_homeItems.back().roomX;
            updateHomeDecorArrows();
            if (m_homeCanMoveRight) {
                homeMoveSelected(+1);
                if (m_homeItems.back().roomX <= addedX) {
                    std::cerr << "[SmokeTest] FAIL: #45 homeMoveSelected right failed\n";
                    return 50;
                }
            }
            render();
            if (!homeDeleteDecoration(m_homeDecorSelectedIdx) || m_homeItems.size() != beforeHomeCnt) {
                std::cerr << "[SmokeTest] FAIL: #45 homeDeleteDecoration failed\n";
                return 51;
            }
            removeInventoryItem(17104907, 1);

            // Replace wallpaper via homeReplaceDecoration
            addInventoryItem(16777217, 1); // 樱花墙纸 position=4
            int wallIdx = -1;
            for (size_t i = 0; i < m_homeItems.size(); ++i) {
                if (m_homeItems[i].room == 1 && m_homeItems[i].position == 4) { wallIdx = static_cast<int>(i); break; }
            }
            if (wallIdx < 0 || !homeReplaceDecoration(wallIdx, 16777217) ||
                m_homeItems[static_cast<size_t>(wallIdx)].id != 16777217) {
                std::cerr << "[SmokeTest] FAIL: #45 homeReplaceDecoration wallpaper failed\n";
                return 52;
            }
            m_homeTipOpen = false;
            m_homeDecorateMode = false;
            std::vector<HomeSaveEntry> savedHome;
            for (const auto& hi : m_homeItems) savedHome.push_back({hi.id, hi.roomX, hi.roomY, hi.room});
            SaveManager::saveHomeData(saveDir(), savedHome);
            std::vector<HomeSaveEntry> reloadedHome;
            if (!SaveManager::loadHomeData(saveDir(), reloadedHome) ||
                reloadedHome[static_cast<size_t>(wallIdx)].id != 16777217) {
                std::cerr << "[SmokeTest] FAIL: #45 homeData save/load round-trip failed\n";
                return 53;
            }
            m_homeItems = m_defaultHomeItems;
            SaveManager::deleteAllSaveFiles(saveDir());

            // #46: QPetTaskList & NpcDialog multi-page pagination
            m_taskDb.setKeyValue("task0", "新手帮助");
            m_taskDb.setKeyValue("task0_hint0", "宠物之家帮助");
            m_taskDb.setKeyValue("task0_hint0_nwf", "宠物之家帮助.nwf");
            refreshTaskList();
            m_hudOverlay = HudOverlay::TaskList;
            render();
            if (m_taskListNames.empty() || m_taskHintNames.empty()) {
                std::cerr << "[SmokeTest] FAIL: #46 QPetTaskList failed to populate from m_taskDb\n";
                return 54;
            }
            handleTaskListClick(286, 6);
            if (m_hudOverlay != HudOverlay::None) {
                std::cerr << "[SmokeTest] FAIL: #46 TaskList close button failed\n";
                return 55;
            }

            std::string longNpcMsg =
                "欢迎来到诺亚世界！这是一段足够长的多页测试对话，用于验证NpcDialog每页四行自动换行与翻页功能。\n"
                "第二段：请照顾好你的宠物，学习英语单词提升等级并装饰你的小屋。";
            openNpcDialog("测试NPC", longNpcMsg, 1001);
            if (m_npcDialogLines.size() <= 4 || m_npcDialogPageStart != 0) {
                std::cerr << "[SmokeTest] FAIL: #46 NpcDialog did not wrap into >4 lines\n";
                return 56;
            }
            render();
            handleMouseUp(295, 210, dRun);
            if (m_hudOverlay != HudOverlay::NpcDialog || m_npcDialogPageStart != 4) {
                std::cerr << "[SmokeTest] FAIL: #46 NpcDialog click did not advance page\n";
                return 57;
            }
            handleMouseUp(295, 210, dRun);
            if (m_hudOverlay != HudOverlay::None) {
                std::cerr << "[SmokeTest] FAIL: #46 NpcDialog final click did not close dialog\n";
                return 58;
            }
        }

        // #47 ~ #50 verification
        {
            // #47: LibraryWnd A-Z search, WordCardWnd, [图书馆] help, and NsrSelectLibWnd probeDictInfo
            openLibrary();
            m_libSearchText = "apple";
            applyLibrarySearch();
            uint32_t foundWid = m_dict.getAZWordId(static_cast<size_t>(m_libFocusIdx));
            if (m_dict.readMainWord(foundWid).rfind("apple", 0) != 0) {
                std::cerr << "[SmokeTest] FAIL: #47 Library A-Z search for 'apple' failed\n";
                return 107;
            }
            render();
            openLibraryWordCard(foundWid);
            if (!m_libCardOpen) {
                std::cerr << "[SmokeTest] FAIL: #47 Library failed to open WordCardWnd\n";
                return 108;
            }
            handleLibraryClick(100, 100); // random body click must NOT close WordCardWnd
            if (!m_libCardOpen) {
                std::cerr << "[SmokeTest] FAIL: #47 WordCardWnd closed on random body click\n";
                return 109;
            }
            handleLibraryClick(295, 20); // X button closes WordCardWnd
            if (m_libCardOpen) {
                std::cerr << "[SmokeTest] FAIL: #47 WordCardWnd X button failed\n";
                return 110;
            }
            handleLibraryClick(260, 20); // Help button (252,13,25,25)
            if (!m_helpPopup.isOpen() || m_helpPopup.bodyUtf8().empty()) {
                std::cerr << "[SmokeTest] FAIL: #47/#50 Library [图书馆] help failed\n";
                return 111;
            }
            m_helpPopup.close();
            closeActiveOverlay();
            openSelectLibModal();
            if (!m_selectLibOpen || m_libCandidates.empty()) {
                std::cerr << "[SmokeTest] FAIL: #47 NsrSelectLibWnd did not discover dict.bin\n";
                return 112;
            }
            m_selectLibOpen = false;

            // #48: School ReviewMode (ReviewSelectPnum -> ReviewSelectLesson) + StudyEditWordWnd
            auto savedLsr = m_lsrWordStates;
            const auto& firstLesson = m_dict.grades()[0].lessons[0];
            LsrWordState dueSt;
            dueSt.year = 2020;
            dueSt.month = 1;
            dueSt.day = 1;
            dueSt.secOfDay = 0;
            dueSt.practiceNum = 1;
            dueSt.reviewStage = 0;
            m_lsrWordStates[firstLesson.firstWordId] = dueSt;
            if (!openMiniGameVenue(7) || m_miniGames.stage() != MiniGameStage::ReviewSelectPnum ||
                m_miniGames.reviewTotalDueCount() < 1) {
                std::cerr << "[SmokeTest] FAIL: #48 School did not open ReviewSelectPnum with due word\n";
                return 113;
            }
            render();
            m_miniGames.handleMouseUp(150, 35); // Stage 0 (20 min)
            if (m_miniGames.stage() != MiniGameStage::ReviewSelectLesson) {
                std::cerr << "[SmokeTest] FAIL: #48 Stage 0 click did not enter ReviewSelectLesson\n";
                return 114;
            }
            m_miniGames.handleMouseUp(260, 95); // Col 2 disabled in Review mode
            if (m_miniGames.stage() != MiniGameStage::ReviewSelectLesson) {
                std::cerr << "[SmokeTest] FAIL: #48 Col 2 edit icon should be disabled in Review mode\n";
                return 115;
            }
            m_miniGames.handleMouseUp(250, 215); // Forward starts review game
            if (m_miniGames.stage() != MiniGameStage::Playing || !m_miniGames.isReviewMode() ||
                m_miniGames.totalQuestions() != 1) {
                std::cerr << "[SmokeTest] FAIL: #48 Review lesson did not start with 1 due word\n";
                return 116;
            }
            closeActiveOverlay();

            // Test StudyEditWordWnd (Col 2)
            m_lsrWordStates.clear();
            if (!openMiniGameVenue(7) || m_miniGames.stage() != MiniGameStage::SelectGrade) {
                std::cerr << "[SmokeTest] FAIL: #48 School without due words did not enter SelectGrade\n";
                return 117;
            }
            m_miniGames.handleMouseUp(250, 215); // Forward -> SelectLesson
            m_miniGames.handleMouseUp(260, 95);  // Col 2 -> EditWords
            if (m_miniGames.stage() != MiniGameStage::EditWords) {
                std::cerr << "[SmokeTest] FAIL: #48 Col 2 click did not open StudyEditWordWnd\n";
                return 118;
            }
            render();
            m_miniGames.handleMouseUp(120, 215); // Unselect All
            m_miniGames.handleMouseUp(260, 215); // Forward must be blocked when all skipped
            if (m_miniGames.stage() != MiniGameStage::EditWords) {
                std::cerr << "[SmokeTest] FAIL: #48 StudyEditWordWnd allowed starting with 0 words\n";
                return 119;
            }
            m_miniGames.handleMouseUp(100, 50); // Re-enable row 0
            m_miniGames.handleMouseUp(260, 215); // Forward starts with 1 word
            if (m_miniGames.stage() != MiniGameStage::Playing || m_miniGames.totalQuestions() != 1 ||
                m_miniGames.skipWordsCount() != firstLesson.wordCount - 1) {
                std::cerr << "[SmokeTest] FAIL: #48 StudyEditWordWnd skip filtering mismatch\n";
                return 120;
            }
            closeActiveOverlay();
            m_lsrWordStates = std::move(savedLsr);

            // #50: Parent-preserving HelpPopup + SystemSet + SysEnv persistence
            m_hudOverlay = HudOverlay::PetStatus;
            bool dRun2 = true;
            handleMouseUp(270, 12, dRun2); // PetStatus help button
            if (!m_helpPopup.isOpen() || m_helpPopup.bodyUtf8().empty()) {
                std::cerr << "[SmokeTest] FAIL: #50 PetStatus help did not open T_help\n";
                return 121;
            }
            render();
            m_helpPopup.handleKeyDown(SDLK_ESCAPE);
            if (m_helpPopup.isOpen() || m_hudOverlay != HudOverlay::PetStatus) {
                std::cerr << "[SmokeTest] FAIL: #50 T_help close did not preserve PetStatus parent\n";
                return 122;
            }
            closeActiveOverlay();

            openSystemSet();
            if (!m_sysSetOpen) {
                std::cerr << "[SmokeTest] FAIL: #50 openSystemSet failed\n";
                return 123;
            }
            render();
            m_sysSetOpen = false;
            std::string tmpEnvDir = saveDir() + "/_smoketest_env";
            SaveManager::saveSysEnv(tmpEnvDir, false, 64);
            bool loadedSound = true;
            int loadedVol = 0;
            if (!SaveManager::loadSysEnv(tmpEnvDir, loadedSound, loadedVol) || loadedSound || loadedVol != 64) {
                std::cerr << "[SmokeTest] FAIL: #50 SysEnv save/load round-trip failed\n";
                return 124;
            }
            std::error_code ec;
            std::filesystem::remove_all(fsFromUtf8(tmpEnvDir), ec);

            // #51 ~ #57: Verify no non-original hotkeys or streak bonuses remain
            enterMap(2, 24, 19);
            int spBefore = m_petSpecies;
            bool dRun3 = true;
            handleKeyAction(m_keymap.mapKeycode(SDLK_F4), SDLK_F4, dRun3);
            handleKeyAction(m_keymap.mapKeycode(SDLK_PAGEUP), SDLK_PAGEUP, dRun3);
            handleKeyAction(m_keymap.mapKeycode(SDLK_PAGEDOWN), SDLK_PAGEDOWN, dRun3);
            if (m_petSpecies != spBefore || m_currentMapId != 2) {
                std::cerr << "[SmokeTest] FAIL: #51 MapView cheat/debug hotkeys still active\n";
                return 125;
            }
            enterHome(1, 160, 200);
            handleKeyAction(m_keymap.mapKeycode(SDLK_PAGEUP), SDLK_PAGEUP, dRun3);
            if (m_homeRoomIdx != 1) {
                std::cerr << "[SmokeTest] FAIL: #51 HomeRoom PageUp shortcut still active\n";
                return 126;
            }
            if (!openMiniGameVenue(3) || !m_miniGames.startSelectedLessonForTest()) {
                std::cerr << "[SmokeTest] FAIL: #55/#56 failed to open ShotGame\n";
                return 127;
            }
            for (const auto& opt : m_miniGames.shotOptions()) {
                if (opt.rfind("1.", 0) == 0 || opt.rfind("2.", 0) == 0 || opt.rfind("3.", 0) == 0) {
                    std::cerr << "[SmokeTest] FAIL: #56 ShotGame option has non-original number prefix: " << opt << "\n";
                    return 128;
                }
            }
            for (int q = 0; q < 3 && m_miniGames.stage() == MiniGameStage::Playing; ++q) {
                m_miniGames.submitTestAnswer();
                for (int s = 0; s < 15; ++s) update(0.1);
            }
            if (m_miniGames.correctCount() >= 3 && m_miniGames.score() != m_miniGames.correctCount() * 20) {
                std::cerr << "[SmokeTest] FAIL: #55 streak bonus still applied to score\n";
                return 129;
            }
            closeActiveOverlay();
        }

        std::cout << "[SmokeTest] PASS: Videos(head_movie.avi+demo.avi) + StartMenu + Home(3 rooms) + All 29 Maps"
                  << " (TotalNPCs=" << totalNpcs << ", TotalMonsterZones=" << totalMonsters << ")"
                  << ", Items=" << m_items.size() << " (Shop=" << shopTotalCount << ")"
                  << ", Dict=" << m_dict.grades().size() << "grades/" << m_dict.maxWordId() << "words"
                  << ", Map18_BGM=bmusic18to27.mp3, Map18_PortalArrow->Map4=OK, Map18_VisibleMonsters=0, Map6_Boss=OK"
                  << ", Map2_BFS_steps=" << bfs.size()
                  << ", SmoothWalk_300ms=" << moved << "px"
                  << ", TownNpcDialog=OK, ShopBuySell=OK, ShopScrollBar=OK, HospitalHeal=OK, Library=OK, Backpack=OK, HomeSleepBath=OK, ArenaSchoolMiniGames(3..9)=OK"
                  << ", OriginalNsrAndMiniGameUi=OK, SilentButtons=OK, NoHudStaminaBar=OK\n";
        return 0;
    }

    updateWindowTitle();
    bool running = true;
    Uint64 prevCounter = SDL_GetPerformanceCounter();
    const double freq = static_cast<double>(SDL_GetPerformanceFrequency());

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            handleEvent(ev, running);
        }

        Uint64 now = SDL_GetPerformanceCounter();
        double dt = std::min(static_cast<double>(now - prevCounter) / freq, 0.05);
        prevCounter = now;

        update(dt);
        render();
        SDL_Delay(16);
    }

    return 0;
}

} // namespace pe
