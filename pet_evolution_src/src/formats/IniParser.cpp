#include "formats/IniParser.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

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

std::string trim(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
    size_t e = s.size();
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
    return s.substr(b, e - b);
}

} // namespace

std::string IniFile::gbkToUtf8(const std::string& raw) {
    if (raw.empty()) return {};
#ifdef _WIN32
    int wlen = MultiByteToWideChar(54936, 0, raw.data(), static_cast<int>(raw.size()), nullptr, 0);
    if (wlen <= 0) {
        wlen = MultiByteToWideChar(936, 0, raw.data(), static_cast<int>(raw.size()), nullptr, 0);
    }
    if (wlen <= 0) return raw;
    std::wstring wide(static_cast<size_t>(wlen), L'\0');
    if (MultiByteToWideChar(54936, 0, raw.data(), static_cast<int>(raw.size()), wide.data(), wlen) <= 0) {
        MultiByteToWideChar(936, 0, raw.data(), static_cast<int>(raw.size()), wide.data(), wlen);
    }
    int ulen = WideCharToMultiByte(CP_UTF8, 0, wide.data(), wlen, nullptr, 0, nullptr, nullptr);
    if (ulen <= 0) return raw;
    std::string utf8(static_cast<size_t>(ulen), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), wlen, utf8.data(), ulen, nullptr, nullptr);
    return utf8;
#else
    return raw;
#endif
}

bool IniFile::load(const std::string& path) {
    m_sections.clear();
    m_sectionOrder.clear();
    std::ifstream in(fsFromUtf8(path), std::ios::binary);
    if (!in.is_open()) return false;

    std::string line;
    std::string currentSection;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty()) continue;
        if (line[0] == ';' || line[0] == '#' || (line.size() >= 2 && line[0] == '/' && line[1] == '/')) continue;
        if (line.front() == '[' && line.back() == ']') {
            currentSection = trim(line.substr(1, line.size() - 2));
            if (m_sections.find(currentSection) == m_sections.end()) {
                m_sectionOrder.push_back(currentSection);
            }
            m_sections[currentSection];
            continue;
        }
        auto eq = line.find('=');
        if (eq != std::string::npos) {
            std::string k = trim(line.substr(0, eq));
            std::string v = trim(line.substr(eq + 1));
            m_sections[currentSection][k] = v;
        }
    }
    return !m_sections.empty();
}

bool IniFile::hasSection(const std::string& section) const {
    return m_sections.find(section) != m_sections.end();
}

std::vector<std::string> IniFile::sectionNames() const {
    return m_sectionOrder;
}

std::string IniFile::getString(const std::string& section, const std::string& key, const std::string& def) const {
    auto sit = m_sections.find(section);
    if (sit == m_sections.end()) return def;
    auto kit = sit->second.find(key);
    if (kit == sit->second.end()) return def;
    return kit->second;
}

int IniFile::getInt(const std::string& section, const std::string& key, int def) const {
    auto s = getString(section, key, "");
    if (s.empty()) return def;
    return std::atoi(s.c_str());
}

bool MapItemDef::containsTile(int tx, int ty) const {
    int w = std::max(1, areaW);
    int h = std::max(1, areaH);
    if (tx < posX || ty < posY || tx >= posX + w || ty >= posY + h) return false;
    int lx = tx - posX;
    int ly = ty - posY;
    if (ly >= 0 && ly < static_cast<int>(areaRows.size())) {
        const std::string& row = areaRows[static_cast<size_t>(ly)];
        if (lx >= 0 && lx < static_cast<int>(row.size())) {
            return row[static_cast<size_t>(lx)] == '1';
        }
    }
    return true;
}

bool MapData::load(const std::string& iniPath) {
    IniFile ini;
    if (!ini.load(iniPath) || !ini.hasSection("Maps")) return false;

    mapId = ini.getInt("Maps", "MapID");
    mapNameUtf8 = IniFile::gbkToUtf8(ini.getString("Maps", "MapName"));
    backgroundId = ini.getInt("Maps", "BackGroundID", mapId);
    musicFile = ini.getString("Maps", "music");
    if (musicFile.empty()) musicFile = ini.getString("Maps", "Music");
    picWidth = ini.getInt("Maps", "picWidth", 320);
    picHeight = ini.getInt("Maps", "picHeight", 240);
    gridWidth = ini.getInt("Maps", "gridWidth", 20);
    gridHeight = ini.getInt("Maps", "gridHeight", 20);
    width = ini.getInt("Maps", "Width", picWidth / (gridWidth > 0 ? gridWidth : 20));
    height = ini.getInt("Maps", "Height", picHeight / (gridHeight > 0 ? gridHeight : 20));
    limitedL = ini.getInt("Maps", "LimitedL", 0);
    limitedH = ini.getInt("Maps", "LimitedH", 0);
    randomForMap = ini.getInt("Maps", "RandomForMap", 0);
    randomForLevel = ini.getInt("Maps", "RandomForLevel", 0);
    randomEvent = ini.getInt("Maps", "RandomEvent", 0);

    monsterIds.clear();
    int monCnt = ini.getInt("Maps", "monsterCnt", 0);
    for (int i = 0; i < monCnt; ++i) {
        int mid = ini.getInt("Maps", "monsterID" + std::to_string(i), 0);
        if (mid > 0) monsterIds.push_back(mid);
    }

    lineSet.clear();
    for (int r = 0; r < height; ++r) {
        lineSet.push_back(ini.getString("Maps", "lineSet" + std::to_string(r), ""));
    }

    items.clear();
    int itemCnt = ini.getInt("Maps", "ItemCnt", 0);
    for (int i = 0; i < itemCnt; ++i) {
        std::string sec = "Item" + std::to_string(i);
        if (!ini.hasSection(sec)) continue;
        MapItemDef d;
        d.mapItemId = ini.getInt(sec, "MapItemID");
        d.itemType = ini.getInt(sec, "ItemType");
        d.itemId = ini.getInt(sec, "ItemID");
        d.enable = ini.getInt(sec, "Enable", 1);
        d.visible = ini.getInt(sec, "Visible", 1);
        d.posX = ini.getInt(sec, "PosX");
        d.posY = ini.getInt(sec, "PosY");
        d.targetMapId = ini.getInt(sec, "MapID");
        d.destX = ini.getInt(sec, "DestinationX");
        d.destY = ini.getInt(sec, "DestinationY");
        d.functionId = ini.getInt(sec, "functionID");
        d.walkToX = ini.getInt(sec, "WalkToX", d.posX);
        d.walkToY = ini.getInt(sec, "WalkToY", d.posY);
        d.areaW = ini.getInt(sec, "AreaW", 0);
        d.areaH = ini.getInt(sec, "AreaH", 0);
        d.randomPos = ini.getInt(sec, "RandomPos", 0);
        d.randomLevel = ini.getInt(sec, "RandomLevel", 0);
        d.selecAAR = ini.getInt(sec, "SelecAAR", 7);
        d.eventId = ini.getInt(sec, "EventID", 0);
        for (int r = 0; r < d.areaH; ++r) {
            d.areaRows.push_back(ini.getString(sec, "Area" + std::to_string(r), ""));
        }
        items.push_back(std::move(d));
    }
    return true;
}

bool MapData::isWalkable(int tx, int ty) const {
    if (tx < 0 || ty < 0 || tx >= width || ty >= height) return false;
    if (ty >= static_cast<int>(lineSet.size())) return false;
    const std::string& row = lineSet[static_cast<size_t>(ty)];
    if (tx >= static_cast<int>(row.size())) return false;
    return row[static_cast<size_t>(tx)] == '1';
}

std::unordered_map<int, NpcDef> loadNpcsFromIni(const std::string& iniPath) {
    std::unordered_map<int, NpcDef> result;
    IniFile ini;
    if (!ini.load(iniPath)) return result;

    int count = ini.getInt("system", "count", 0);
    for (int i = 0; i < count; ++i) {
        std::string sec = "npc" + std::to_string(i);
        if (!ini.hasSection(sec)) continue;
        NpcDef n;
        n.id = ini.getInt(sec, "ID", 0);
        n.nameUtf8 = IniFile::gbkToUtf8(ini.getString(sec, "Name"));
        n.headPng = ini.getInt(sec, "headPng", 0);
        n.wordsUtf8 = IniFile::gbkToUtf8(ini.getString(sec, "words"));
        int ccnt = ini.getInt(sec, "CartonCnt", 0);
        for (int c = 0; c < ccnt; ++c) {
            int cid = ini.getInt(sec, "Carton" + std::to_string(c), 0);
            if (cid > 0) n.cartonIds.push_back(cid);
        }
        if (n.id != 0) {
            result.emplace(n.id, std::move(n));
        }
    }
    return result;
}

std::unordered_map<int, MonsterDef> loadMonstersFromIni(const std::string& iniPath) {
    std::unordered_map<int, MonsterDef> result;
    IniFile ini;
    if (!ini.load(iniPath)) return result;

    int count = ini.getInt("system", "count", 0);
    for (int i = 0; i < count; ++i) {
        std::string sec = "monster" + std::to_string(i);
        if (!ini.hasSection(sec)) continue;
        MonsterDef m;
        m.id = ini.getInt(sec, "ID", 0);
        m.nameUtf8 = IniFile::gbkToUtf8(ini.getString(sec, "Name"));
        auto parseFormula = [&](const char* key, int& outMul, int& outAdd) {
            outMul = 0;
            outAdd = 0;
            std::string expr = ini.getString(sec, key);
            if (!expr.empty()) {
                std::sscanf(expr.c_str(), "L*%d+%d", &outMul, &outAdd);
            }
        };
        parseFormula("charm", m.charmMul, m.charmAdd);
        parseFormula("strong", m.strongMul, m.strongAdd);
        parseFormula("brains", m.brainsMul, m.brainsAdd);
        parseFormula("experience", m.expMul, m.expAdd);
        parseFormula("thew", m.thewMul, m.thewAdd);
        m.iconId = ini.getInt(sec, "Icon", 0);
        m.headPng = ini.getInt(sec, "headPng", 0);
        m.afterWarEvent = ini.getInt(sec, "AfterwarEvent", 0);
        m.afterAnswerEvent = ini.getInt(sec, "AfteranswerEvent", 0);
        m.fallWarEvent = ini.getInt(sec, "fallWarEvent", 0);
        m.wordsUtf8 = IniFile::gbkToUtf8(ini.getString(sec, "words"));
        int ccnt = ini.getInt(sec, "CartonCnt", 0);
        for (int c = 0; c < ccnt; ++c) {
            int cid = ini.getInt(sec, "Carton" + std::to_string(c), 0);
            if (cid > 0) m.cartonIds.push_back(cid);
        }
        int wcnt = ini.getInt(sec, "WaitCnt", 0);
        for (int w = 0; w < wcnt; ++w) {
            int wid = ini.getInt(sec, "Wait" + std::to_string(w), 0);
            if (wid > 0) m.waitIds.push_back(wid);
        }
        int acnt = ini.getInt(sec, "ActionCnt", 0);
        for (int a = 0; a < acnt; ++a) {
            int aid = ini.getInt(sec, "Action" + std::to_string(a), 0);
            if (aid > 0) m.actionIds.push_back(aid);
        }
        if (m.id != 0) {
            result.emplace(m.id, std::move(m));
        }
    }
    return result;
}

std::unordered_map<int, EventDef> loadEventsFromIni(const std::string& iniPath) {
    std::unordered_map<int, EventDef> result;
    IniFile ini;
    if (!ini.load(iniPath)) return result;

    int count = ini.getInt("system", "count", 0);
    for (int i = 0; i < count; ++i) {
        std::string sec = "event" + std::to_string(i);
        if (!ini.hasSection(sec)) continue;
        EventDef ev;
        ev.id = ini.getInt(sec, "ID", 0);
        ev.nameUtf8 = IniFile::gbkToUtf8(ini.getString(sec, "Name"));
        ev.wordsUtf8 = IniFile::gbkToUtf8(ini.getString(sec, "words"));
        ev.minMoney = ini.getInt(sec, "minMoney", 0);
        int lostCnt = ini.getInt(sec, "LostCnt", 0);
        for (int k = 0; k < lostCnt; ++k) {
            int lid = ini.getInt(sec, "LostID" + std::to_string(k), 0);
            int lrd = ini.getInt(sec, "LostRD" + std::to_string(k), 0);
            ev.drops.emplace_back(lid, lrd);
        }
        ev.rewards = ini.getInt(sec, "Rewards", 0);
        ev.count = ini.getInt(sec, "count", 0);
        if (ev.id != 0) {
            result.emplace(ev.id, std::move(ev));
        }
    }
    return result;
}

std::vector<FightQuestionDef> loadFightQuestions(const std::string& txtPath) {
    std::vector<FightQuestionDef> result;
    std::ifstream in(fsFromUtf8(txtPath), std::ios::binary);
    if (!in.is_open()) return result;

    std::string line;
    while (std::getline(in, line)) {
        if (trim(line) != "[question]") continue;
        std::string raw[5];
        bool ok = true;
        for (int k = 0; k < 5; ++k) {
            if (!std::getline(in, raw[k])) {
                ok = false;
                break;
            }
            raw[k] = trim(raw[k]);
        }
        if (!ok) break;
        FightQuestionDef q;
        q.questionUtf8 = IniFile::gbkToUtf8(raw[0]);
        q.optionsUtf8[0] = IniFile::gbkToUtf8(raw[1]);
        q.optionsUtf8[1] = IniFile::gbkToUtf8(raw[2]);
        q.optionsUtf8[2] = IniFile::gbkToUtf8(raw[3]);
        q.rightAnswer = raw[4];
        result.push_back(std::move(q));
    }
    return result;
}

std::vector<HomeItemDef> loadHomeItemsFromIni(const std::string& iniPath) {
    std::vector<HomeItemDef> result;
    IniFile ini;
    if (!ini.load(iniPath)) return result;

    int count = ini.getInt("system", "count", 0);
    for (int i = 0; i < count; ++i) {
        std::string sec = "Item" + std::to_string(i);
        if (!ini.hasSection(sec)) continue;
        HomeItemDef h;
        h.id = ini.getInt(sec, "ID", 0);
        h.nameUtf8 = IniFile::gbkToUtf8(ini.getString(sec, "Name"));
        h.room = ini.getInt(sec, "room", 0);
        h.roomX = ini.getInt(sec, "room_x", 0);
        h.roomY = ini.getInt(sec, "room_y", 0);
        h.position = ini.getInt(sec, "position", 0);
        h.moved = ini.getInt(sec, "moved", 0);
        h.functionId = ini.getInt(sec, "function", -1);
        h.cleanness = ini.getInt(sec, "cleanness", 0);
        h.bloodPerSec = ini.getInt(sec, "bloodPerSec", 0);
        h.pictureId = ini.getInt(sec, "picture", 0);
        h.iconId = ini.getInt(sec, "icon", 0);
        result.push_back(std::move(h));
    }
    return result;
}

int ItemDef::shopCategory() const {
    const int hi = (id >> 16) & 0xFFFF;
    if (hi >= 0x010B && hi <= 0x010D) return 0; // 消耗
    if (hi >= 0x0100 && hi <= 0x0107) return 1; // 装饰
    if (hi >= 0x0108 && hi <= 0x010A) return 2; // 装备
    return -1;
}

std::unordered_map<int, ItemDef> loadItemsFromIni(const std::string& iniPath) {
    std::unordered_map<int, ItemDef> result;
    IniFile ini;
    if (!ini.load(iniPath)) return result;

    int order = 0;
    for (const std::string& sec : ini.sectionNames()) {
        if (sec.rfind("Item", 0) != 0) continue;
        ItemDef item;
        item.id = ini.getInt(sec, "ID", 0);
        if (item.id == 0) continue;
        item.orderIdx = order++;
        item.nameUtf8 = IniFile::gbkToUtf8(ini.getString(sec, "Name"));
        item.bewriteUtf8 = IniFile::gbkToUtf8(ini.getString(sec, "bewrite"));
        item.inShop = ini.getInt(sec, "InShop", 0) != 0;
        item.canTrade = ini.getInt(sec, "CanTrade", 0) != 0;
        item.price = ini.getInt(sec, "price", 0);
        item.iconId = ini.getInt(sec, "icon", 0);
        item.levelLimit = ini.getInt(sec, "levellmt", 0);
        item.strong = ini.getInt(sec, "strong", 0);
        item.brains = ini.getInt(sec, "brains", 0);
        item.charm = ini.getInt(sec, "charm", 0);
        item.bloodMax = ini.getInt(sec, "bloodMax", 0);
        item.dear = ini.getInt(sec, "dear", 0);
        item.addWhat = ini.getInt(sec, "addwhat", 0);
        item.efficacy = ini.getInt(sec, "efficacy", 0);
        item.addMood = ini.getInt(sec, "addmood", 0);
        item.position = ini.getInt(sec, "position", 0);
        item.moved = ini.getInt(sec, "moved", 0);
        item.pictureId = ini.getInt(sec, "picture", 0);
        item.cleanness = ini.getInt(sec, "cleanness", 0);
        item.bloodPerSec = ini.getInt(sec, "bloodPerSec", 0);
        item.functionId = ini.getInt(sec, "function", -1);
        result.emplace(item.id, std::move(item));
    }
    return result;
}

} // namespace pe
