#pragma once

#include <array>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace pe {

class IniFile {
public:
    bool load(const std::string& path);

    bool hasSection(const std::string& section) const;
    std::vector<std::string> sectionNames() const;
    std::string getString(const std::string& section, const std::string& key, const std::string& def = "") const;
    int getInt(const std::string& section, const std::string& key, int def = 0) const;

    // Raw GB18030 converted to UTF-8 for display/logging on Windows
    static std::string gbkToUtf8(const std::string& raw);

private:
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> m_sections;
    std::vector<std::string> m_sectionOrder;
};

struct MapItemDef {
    int mapItemId = 0;
    int itemType = 0;      // 2=building/function, 3=portal, 5=NPC, 7=event/obstacle
    int itemId = 0;        // image ID or NPC ID
    int enable = 0;
    int visible = 0;
    int posX = 0;          // tile X
    int posY = 0;          // tile Y
    int targetMapId = 0;
    int destX = 0;
    int destY = 0;
    int functionId = 0;
    int walkToX = 0;
    int walkToY = 0;
    int areaW = 0;
    int areaH = 0;
    int randomPos = 0;
    int randomLevel = 0;
    int selecAAR = 7;
    int eventId = 0;
    std::vector<std::string> areaRows;

    bool containsTile(int tx, int ty) const;
};

struct NpcDef {
    int id = 0;
    std::string nameUtf8;
    int headPng = 0;
    std::string wordsUtf8;
    std::vector<int> cartonIds;
};

struct MonsterDef {
    int id = 0;
    std::string nameUtf8;
    int charmMul = 0;
    int charmAdd = 0;
    int strongMul = 0;
    int strongAdd = 0;
    int brainsMul = 0;
    int brainsAdd = 0;
    int expMul = 0;
    int expAdd = 0;
    int thewMul = 0;
    int thewAdd = 0;
    int iconId = 0;
    int headPng = 0;
    int afterWarEvent = 0;
    int afterAnswerEvent = 0;
    int fallWarEvent = 0;
    std::string wordsUtf8;
    std::vector<int> cartonIds;
    std::vector<int> waitIds;
    std::vector<int> actionIds;
};

struct EventDef {
    int id = 0;
    std::string nameUtf8;
    std::string wordsUtf8;
    int minMoney = 0;
    std::vector<std::pair<int, int>> drops; // (LostID, LostRD)
    int rewards = 0;
    int count = 0;
};

struct FightQuestionDef {
    std::string questionUtf8;
    std::array<std::string, 3> optionsUtf8;
    std::string rightAnswer;
};

struct HomeItemDef {
    int id = 0;
    std::string nameUtf8;
    int room = 0;      // 0=bathroom, 1=parlor, 2=bedroom
    int roomX = 0;     // pixel x in 320x240
    int roomY = 0;     // pixel y in 320x240
    int position = 0;  // 0=ceiling, 1=wall decor, 2=back-floor, 3=front-floor, 4=wallpaper, 5=floor, 6/7=furniture, 8=door
    int moved = 0;
    int functionId = -1;
    int cleanness = 0;
    int bloodPerSec = 0;
    int pictureId = 0;
    int iconId = 0;
};

struct ItemDef {
    int id = 0;
    int orderIdx = 0;
    int price = 0;
    int iconId = 0;
    int levelLimit = 0;
    int strong = 0;
    int brains = 0;
    int charm = 0;
    int bloodMax = 0;
    int dear = 0;
    int addWhat = 0;
    int efficacy = 0;
    int addMood = 0;
    int position = 0;
    int moved = 0;
    int pictureId = 0;
    int cleanness = 0;
    int bloodPerSec = 0;
    int functionId = -1;
    bool inShop = false;
    bool canTrade = false;
    std::string nameUtf8;
    std::string bewriteUtf8;

    int shopCategory() const; // 0=consume, 1=decorate, 2=equip, -1=other
};

struct MapData {
    int mapId = 0;
    std::string mapNameUtf8;
    int backgroundId = 0;
    std::string musicFile;
    int picWidth = 320;
    int picHeight = 240;
    int gridWidth = 20;
    int gridHeight = 20;
    int width = 16;
    int height = 12;
    int limitedL = 0;
    int limitedH = 0;
    int randomForMap = 0;
    int randomForLevel = 0;
    int randomEvent = 0;
    std::vector<int> monsterIds;
    std::vector<std::string> lineSet;
    std::vector<MapItemDef> items;

    bool load(const std::string& iniPath);
    bool isWalkable(int tx, int ty) const;
};

std::unordered_map<int, NpcDef> loadNpcsFromIni(const std::string& iniPath);
std::unordered_map<int, MonsterDef> loadMonstersFromIni(const std::string& iniPath);
std::unordered_map<int, EventDef> loadEventsFromIni(const std::string& iniPath);
std::vector<FightQuestionDef> loadFightQuestions(const std::string& txtPath);
std::vector<HomeItemDef> loadHomeItemsFromIni(const std::string& iniPath);
std::unordered_map<int, ItemDef> loadItemsFromIni(const std::string& iniPath);

} // namespace pe
