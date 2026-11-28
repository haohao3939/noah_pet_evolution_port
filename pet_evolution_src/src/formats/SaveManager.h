#pragma once

#include "game/MiniGames.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace pe {

struct PetSaveData {
    int32_t version = 11;
    int32_t petId = 1; // 1..3
    std::string nicknameUtf8;
    int32_t vocation = 2; // 0=勇士, 1=智者, 2=舞者
    std::array<int32_t, 6> birth{}; // Y, M, D, h, m, s
    int32_t energy = 100;
    int32_t strength = 30;
    int32_t wisdom = 30;
    int32_t agility = 40;
    int32_t exp = 100;
    int32_t level = 1;
    int32_t maxLevel = 29;
    int32_t money = 200;
    int32_t hunger = 100;
    int32_t cleanness = 100;
    int32_t health = 80;
    int32_t friendly = 80;
    int32_t mood = 80;
    int32_t maxEnergy = 100;
    int32_t maxHunger = 100;
    int32_t maxCleanness = 100;
    int32_t maxHealth = 100;
    int32_t maxFriendly = 100;
    int32_t maxMood = 100;
    std::array<int32_t, 6> lastSave{}; // Y, M, D, h, m, s
    int32_t potential = 0;
    int32_t potentialUsed = 0;
};

struct ResSaveEntry {
    int32_t id = 0;
    int32_t verdict = 0;
    int32_t num = 0;
};

struct HomeSaveEntry {
    int32_t id = 0;
    int32_t x = 0;
    int32_t y = 0;
    int32_t room = 0;
};

struct NsrState {
    int32_t contestWordNum = 0;
    int32_t schoolWordNum = 0;
    int32_t defaultLibId = 1;
    std::vector<std::string> libPaths{"dict.bin"};
};

class TaskDatabase {
public:
    void open(const std::string& saveDir);
    std::string queryValue(const std::string& key) const;
    void setKeyValue(const std::string& key, const std::string& value);
    bool save(const std::string& saveDir);
    void reset(const std::string& saveDir);

private:
    std::map<std::string, std::string> m_kv;
    bool m_changed = false;
};

class SaveManager {
public:
    static std::array<int32_t, 11> getPetPropertyInitRow(int vocation);
    static PetSaveData initNewPet(int speciesId, const std::string& peRoot);

    static bool hasValidPetSave(const std::string& saveDir);
    static bool savePetData(const std::string& saveDir, PetSaveData& data);
    static bool loadPetData(const std::string& saveDir, PetSaveData& out);

    static bool saveResData(const std::string& saveDir, const std::vector<ResSaveEntry>& entries);
    static bool loadResData(const std::string& saveDir, const std::string& peRoot, int petSpecies,
                            std::vector<ResSaveEntry>& out);

    static bool saveArmsData(const std::string& saveDir, const std::array<int32_t, 5>& arms);
    static bool loadArmsData(const std::string& saveDir, std::array<int32_t, 5>& out);

    static bool saveHomeData(const std::string& saveDir, const std::vector<HomeSaveEntry>& entries);
    static bool loadHomeData(const std::string& saveDir, std::vector<HomeSaveEntry>& out);

    static bool saveNsrFile(const std::string& saveDir, const NsrState& state);
    static bool loadNsrFile(const std::string& saveDir, NsrState& out);

    static std::string lsrFileNameForLib(const std::string& libRelPath);
    static bool saveLsrFile(const std::string& saveDir, int maxWordId,
                            const std::unordered_map<uint32_t, LsrWordState>& states,
                            const std::string& libFileName = "dict.bin");
    static bool loadLsrFile(const std::string& saveDir, int maxWordId,
                            std::unordered_map<uint32_t, LsrWordState>& out,
                            const std::string& libFileName = "dict.bin");

    static bool saveSysEnv(const std::string& saveDir, bool soundOn, int volume);
    static bool loadSysEnv(const std::string& saveDir, bool& outSoundOn, int& outVolume);

    static void deleteAllSaveFiles(const std::string& saveDir);
};

} // namespace pe
