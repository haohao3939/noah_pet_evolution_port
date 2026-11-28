#include "formats/SaveManager.h"
#include "formats/IniParser.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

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

std::vector<uint8_t> readAllBytes(const std::string& utf8Path) {
    std::ifstream in(fsFromUtf8(utf8Path), std::ios::binary | std::ios::ate);
    if (!in.is_open()) return {};
    auto sz = in.tellg();
    if (sz <= 0) return {};
    in.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    in.read(reinterpret_cast<char*>(buf.data()), sz);
    if (!in) return {};
    return buf;
}

bool writeAllBytes(const std::string& utf8Path, const void* data, size_t size) {
    std::filesystem::path p = fsFromUtf8(utf8Path);
    std::error_code ec;
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
    }
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;
    out.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
    return static_cast<bool>(out);
}

void writeU16(std::vector<uint8_t>& buf, size_t off, uint16_t v) {
    buf[off + 0] = static_cast<uint8_t>(v & 0xFF);
    buf[off + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
}

void writeI32(std::vector<uint8_t>& buf, size_t off, int32_t v) {
    uint32_t u = static_cast<uint32_t>(v);
    buf[off + 0] = static_cast<uint8_t>(u & 0xFF);
    buf[off + 1] = static_cast<uint8_t>((u >> 8) & 0xFF);
    buf[off + 2] = static_cast<uint8_t>((u >> 16) & 0xFF);
    buf[off + 3] = static_cast<uint8_t>((u >> 24) & 0xFF);
}

void writeF32(std::vector<uint8_t>& buf, size_t off, float v) {
    uint32_t u = 0;
    std::memcpy(&u, &v, sizeof(u));
    writeI32(buf, off, static_cast<int32_t>(u));
}

uint16_t readU16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

int32_t readI32(const uint8_t* p) {
    uint32_t u = static_cast<uint32_t>(p[0]) |
                 (static_cast<uint32_t>(p[1]) << 8) |
                 (static_cast<uint32_t>(p[2]) << 16) |
                 (static_cast<uint32_t>(p[3]) << 24);
    return static_cast<int32_t>(u);
}

float readF32(const uint8_t* p) {
    uint32_t u = static_cast<uint32_t>(readI32(p));
    float f = 0.0f;
    std::memcpy(&f, &u, sizeof(f));
    return f;
}

uint8_t computeXorChecksum(const uint8_t* data, size_t len) {
    if (len == 0) return 0;
    uint8_t c = data[0];
    for (size_t i = 1; i < len; ++i) {
        c ^= data[i];
    }
    return c;
}

std::array<int32_t, 6> currentTimeArray() {
    std::time_t now = std::time(nullptr);
    std::tm lt{};
#ifdef _WIN32
    localtime_s(&lt, &now);
#else
    localtime_r(&now, &lt);
#endif
    return {lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec};
}

std::string trimAscii(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
    size_t e = s.size();
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
    return s.substr(b, e - b);
}

std::string utf16LeToUtf8(const uint8_t* buf, size_t charCount) {
    if (charCount == 0) return {};
#ifdef _WIN32
    std::vector<wchar_t> wbuf(charCount);
    for (size_t i = 0; i < charCount; ++i) {
        wbuf[i] = static_cast<wchar_t>(readU16(buf + i * 2));
    }
    int len = WideCharToMultiByte(CP_UTF8, 0, wbuf.data(), static_cast<int>(charCount), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wbuf.data(), static_cast<int>(charCount), out.data(), len, nullptr, nullptr);
    return out;
#else
    std::string out;
    for (size_t i = 0; i < charCount; ++i) {
        uint16_t ch = readU16(buf + i * 2);
        if (ch < 0x80) {
            out.push_back(static_cast<char>(ch));
        } else if (ch < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (ch >> 6)));
            out.push_back(static_cast<char>(0x80 | (ch & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xE0 | (ch >> 12)));
            out.push_back(static_cast<char>(0x80 | ((ch >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (ch & 0x3F)));
        }
    }
    return out;
#endif
}

uint32_t utf8ToUtf16LeFixed32(const std::string& utf8, uint8_t* dst64) {
    std::memset(dst64, 0, 64);
    if (utf8.empty()) return 0;
#ifdef _WIN32
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (wlen <= 0) return 0;
    std::wstring w(static_cast<size_t>(wlen), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), w.data(), wlen);
    size_t n = std::min<size_t>(31, w.size());
    for (size_t i = 0; i < n; ++i) {
        uint16_t u = static_cast<uint16_t>(w[i]);
        dst64[i * 2] = static_cast<uint8_t>(u & 0xFF);
        dst64[i * 2 + 1] = static_cast<uint8_t>((u >> 8) & 0xFF);
    }
    return static_cast<uint32_t>(n);
#else
    size_t i = 0;
    size_t n = 0;
    while (i < utf8.size() && n < 31) {
        uint8_t c = static_cast<uint8_t>(utf8[i]);
        uint32_t cp = 0;
        if (c < 0x80) { cp = c; i += 1; }
        else if ((c & 0xE0) == 0xC0 && i + 1 < utf8.size()) { cp = ((c & 0x1F) << 6) | (utf8[i + 1] & 0x3F); i += 2; }
        else if ((c & 0xF0) == 0xE0 && i + 2 < utf8.size()) { cp = ((c & 0x0F) << 12) | ((utf8[i + 1] & 0x3F) << 6) | (utf8[i + 2] & 0x3F); i += 3; }
        else { cp = '?'; i += 1; }
        uint16_t u = static_cast<uint16_t>(cp & 0xFFFF);
        dst64[n * 2] = static_cast<uint8_t>(u & 0xFF);
        dst64[n * 2 + 1] = static_cast<uint8_t>((u >> 8) & 0xFF);
        ++n;
    }
    return static_cast<uint32_t>(n);
#endif
}

constexpr size_t kPetPayloadSize = 0x188; // 392 bytes (T_smart_role + 0x28 .. + 0x1b0)

} // namespace

// -----------------------------------------------------------------------------
// TaskDatabase (pettask.db) - 1:1 with QMyDatabase.c:144-293
// -----------------------------------------------------------------------------

void TaskDatabase::open(const std::string& saveDir) {
    m_kv.clear();
    m_changed = false;
    std::string path = saveDir + "/pettask.db";
    std::ifstream in(fsFromUtf8(path), std::ios::binary);
    if (!in.is_open()) {
        setKeyValue("task0_hint0_nwf", "宠物之家帮助.nwf");
        return;
    }
    std::string line;
    while (std::getline(in, line)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = trimAscii(line.substr(0, eq));
        std::string v = trimAscii(line.substr(eq + 1));
        if (!k.empty() && !v.empty()) {
            m_kv[k] = v;
        }
    }
}

std::string TaskDatabase::queryValue(const std::string& key) const {
    auto it = m_kv.find(key);
    return (it != m_kv.end()) ? it->second : std::string{};
}

void TaskDatabase::setKeyValue(const std::string& key, const std::string& value) {
    if (key.empty() || value.empty()) return;
    auto it = m_kv.find(key);
    if (it == m_kv.end()) {
        m_kv.emplace(key, value);
        m_changed = true;
    } else if (it->second != value) {
        it->second = value;
        m_changed = true;
    }
}

bool TaskDatabase::save(const std::string& saveDir) {
    if (!m_changed || m_kv.empty()) return true;
    std::ostringstream oss;
    for (const auto& [k, v] : m_kv) {
        oss << k << " = " << v << "\n";
    }
    std::string content = oss.str();
    if (!writeAllBytes(saveDir + "/pettask.db", content.data(), content.size())) {
        return false;
    }
    m_changed = false;
    return true;
}

void TaskDatabase::reset(const std::string& saveDir) {
    m_kv.clear();
    m_changed = false;
    std::error_code ec;
    std::filesystem::remove(fsFromUtf8(saveDir + "/pettask.db"), ec);
    setKeyValue("task0_hint0_nwf", "宠物之家帮助.nwf");
}

// -----------------------------------------------------------------------------
// SaveManager
// -----------------------------------------------------------------------------

std::array<int32_t, 11> SaveManager::getPetPropertyInitRow(int vocation) {
    // Exact pet_property_init_data table from bin_mips/engspirit @ 0x722750
    static constexpr std::array<std::array<int32_t, 11>, 3> kInitData = {{
        {50, 50, 20, 30, 30, 0, 30, 30, 80, 80, 0}, // vocation 0 (勇士 / pet 3 艾普伦)
        {30, 15, 50, 35, 30, 0, 30, 30, 80, 80, 0}, // vocation 1 (智者 / pet 2 嘟嘟卡)
        {40, 30, 30, 40, 30, 0, 30, 30, 80, 80, 0}, // vocation 2 (舞者 / pet 1 薇小朵)
    }};
    int idx = std::clamp(vocation, 0, 2);
    return kInitData[static_cast<size_t>(idx)];
}

PetSaveData SaveManager::initNewPet(int speciesId, const std::string& peRoot) {
    PetSaveData d;
    d.version = 11;
    d.petId = std::clamp(speciesId, 1, 3);
    d.vocation = (d.petId == 1) ? 2 : (d.petId == 2 ? 1 : 0);
    d.nicknameUtf8 = (d.petId == 1) ? "薇小朵" : (d.petId == 2 ? "嘟嘟卡" : "艾普伦");

    // Parse pe/icons/pet_info/info_index.txt (4 non-empty lines per pet)
    auto idxBytes = readAllBytes(peRoot + "/icons/pet_info/info_index.txt");
    if (!idxBytes.empty()) {
        std::string raw(reinterpret_cast<const char*>(idxBytes.data()), idxBytes.size());
        std::istringstream iss(raw);
        std::vector<std::string> tokens;
        std::string line;
        while (std::getline(iss, line)) {
            std::string t = trimAscii(line);
            if (!t.empty()) tokens.push_back(t);
        }
        size_t base = static_cast<size_t>(d.petId - 1) * 4;
        if (base + 3 < tokens.size()) {
            try {
                d.vocation = std::clamp(std::stoi(tokens[base]), 0, 2);
            } catch (...) {
            }
            std::string nameFile = tokens[base + 3];
            auto nameBytes = readAllBytes(peRoot + "/icons/pet_info/" + nameFile);
            if (!nameBytes.empty()) {
                std::string rawName(reinterpret_cast<const char*>(nameBytes.data()), nameBytes.size());
                std::string u8 = trimAscii(IniFile::gbkToUtf8(rawName));
                if (!u8.empty()) d.nicknameUtf8 = u8;
            }
        }
    }

    auto row = getPetPropertyInitRow(d.vocation);
    d.level = 1;
    d.maxLevel = 29;
    d.money = 200;
    d.exp = 100;
    d.strength = row[1];
    d.wisdom = row[2];
    d.agility = row[3];
    d.maxEnergy = row[0] * d.level + d.strength * 2 + d.wisdom + d.agility;
    d.energy = d.maxEnergy;
    d.maxHunger = row[4] * d.level + 70;
    d.hunger = d.maxHunger;
    d.maxCleanness = row[7] * d.level + 70;
    d.cleanness = d.maxCleanness;
    d.maxFriendly = row[6] * d.level + 70;
    d.friendly = 80;
    d.health = 80;
    d.maxHealth = 100;
    d.mood = 80;
    d.maxMood = 100;
    d.potential = row[10];
    d.potentialUsed = 0;
    d.birth = currentTimeArray();
    d.lastSave = d.birth;
    return d;
}

bool SaveManager::hasValidPetSave(const std::string& saveDir) {
    PetSaveData tmp;
    return loadPetData(saveDir, tmp);
}

bool SaveManager::savePetData(const std::string& saveDir, PetSaveData& data) {
    data.version = 11;
    data.lastSave = currentTimeArray();

    std::vector<uint8_t> buf(4 + kPetPayloadSize + 2, 0);
    writeI32(buf, 0, static_cast<int32_t>(kPetPayloadSize + 2)); // 0x18a

    uint8_t* p = buf.data() + 4;
    // Offsets relative to T_smart_role + 0x28
    std::vector<uint8_t> payload(kPetPayloadSize, 0);
    writeI32(payload, 0x04, data.version);
    writeI32(payload, 0x08, data.petId);
    uint32_t nickLen = utf8ToUtf16LeFixed32(data.nicknameUtf8, payload.data() + 0x0c);
    writeI32(payload, 0x4c, static_cast<int32_t>(nickLen));
    writeI32(payload, 0xa8, data.vocation);
    for (size_t i = 0; i < 6; ++i) {
        writeI32(payload, 0xac + i * 4, data.birth[i]);
    }
    writeI32(payload, 0xc8, data.energy);
    writeI32(payload, 0xcc, data.strength);
    writeI32(payload, 0xd0, data.wisdom);
    writeI32(payload, 0xd4, data.agility);
    writeI32(payload, 0xd8, data.exp);
    writeI32(payload, 0xdc, data.level);
    writeI32(payload, 0xe0, data.maxLevel);
    writeI32(payload, 0xe8, data.money);
    writeI32(payload, 0xfc, data.hunger);
    writeI32(payload, 0x104, data.cleanness);
    writeI32(payload, 0x108, data.mood);
    writeI32(payload, 0x10c, data.friendly);
    writeI32(payload, 0x110, data.health);
    writeI32(payload, 0x114, data.maxEnergy);
    writeI32(payload, 0x118, data.maxHunger);
    writeI32(payload, 0x120, data.maxCleanness);
    writeI32(payload, 0x124, data.maxMood);
    writeI32(payload, 0x128, data.maxFriendly);
    writeI32(payload, 0x12c, data.maxHealth);
    for (size_t i = 0; i < 6; ++i) {
        writeI32(payload, 0x168 + i * 4, data.lastSave[i]);
    }
    writeI32(payload, 0x180, data.potential);
    writeI32(payload, 0x184, data.potentialUsed);

    std::memcpy(p, payload.data(), kPetPayloadSize);
    // Matches pet_save (_global.c:1610-1621): useCheck=0, checkCode=0
    buf[4 + kPetPayloadSize] = 0;
    buf[4 + kPetPayloadSize + 1] = 0;

    return writeAllBytes(saveDir + "/petData", buf.data(), buf.size());
}

bool SaveManager::loadPetData(const std::string& saveDir, PetSaveData& out) {
    auto buf = readAllBytes(saveDir + "/petData");
    if (buf.size() < 6) return false;
    uint32_t dataLen = static_cast<uint32_t>(readI32(buf.data()));
    if (static_cast<size_t>(dataLen) + 4 != buf.size()) return false;
    if (dataLen < kPetPayloadSize + 2) return false;
    size_t payloadLen = dataLen - 2;
    if (payloadLen != kPetPayloadSize) return false;

    const uint8_t* p = buf.data() + 4;
    uint8_t useCheck = buf[4 + payloadLen];
    uint8_t checkCode = buf[4 + payloadLen + 1];
    if (useCheck != 0 && computeXorChecksum(p, payloadLen) != checkCode) {
        return false;
    }

    int32_t ver = readI32(p + 0x04);
    if (ver != 11) return false;

    out = PetSaveData{};
    out.version = ver;
    out.petId = std::clamp(readI32(p + 0x08), 1, 3);
    int32_t nickLen = std::clamp(readI32(p + 0x4c), 0, 31);
    out.nicknameUtf8 = utf16LeToUtf8(p + 0x0c, static_cast<size_t>(nickLen));
    out.vocation = std::clamp(readI32(p + 0xa8), 0, 2);
    for (size_t i = 0; i < 6; ++i) {
        out.birth[i] = readI32(p + 0xac + i * 4);
    }
    out.energy = readI32(p + 0xc8);
    out.strength = readI32(p + 0xcc);
    out.wisdom = readI32(p + 0xd0);
    out.agility = readI32(p + 0xd4);
    out.exp = readI32(p + 0xd8);
    out.level = std::max(1, readI32(p + 0xdc));
    out.maxLevel = readI32(p + 0xe0);
    out.money = readI32(p + 0xe8);
    out.hunger = readI32(p + 0xfc);
    out.cleanness = readI32(p + 0x104);
    out.mood = readI32(p + 0x108);
    out.friendly = readI32(p + 0x10c);
    out.health = readI32(p + 0x110);
    out.maxEnergy = std::max(1, readI32(p + 0x114));
    out.maxHunger = std::max(1, readI32(p + 0x118));
    out.maxCleanness = std::max(1, readI32(p + 0x120));
    out.maxMood = std::max(1, readI32(p + 0x124));
    out.maxFriendly = std::max(1, readI32(p + 0x128));
    out.maxHealth = std::max(1, readI32(p + 0x12c));
    for (size_t i = 0; i < 6; ++i) {
        out.lastSave[i] = readI32(p + 0x168 + i * 4);
    }
    out.potential = readI32(p + 0x180);
    out.potentialUsed = readI32(p + 0x184);
    return true;
}

bool SaveManager::saveResData(const std::string& saveDir, const std::vector<ResSaveEntry>& entries) {
    std::vector<uint8_t> buf(8 + entries.size() * 12, 0);
    writeF32(buf, 0, 1.0f);
    writeI32(buf, 4, static_cast<int32_t>(entries.size()));
    for (size_t i = 0; i < entries.size(); ++i) {
        size_t o = 8 + i * 12;
        writeI32(buf, o + 0, entries[i].id);
        writeI32(buf, o + 4, entries[i].verdict);
        writeI32(buf, o + 8, entries[i].num);
    }
    return writeAllBytes(saveDir + "/resData", buf.data(), buf.size());
}

bool SaveManager::loadResData(const std::string& saveDir, const std::string& peRoot, int petSpecies,
                              std::vector<ResSaveEntry>& out) {
    out.clear();
    auto parseResBytes = [&](const std::vector<uint8_t>& buf) -> bool {
        if (buf.size() < 8) return false;
        float ver = readF32(buf.data());
        if (ver < 1.0f) return false;
        int32_t cnt = readI32(buf.data() + 4);
        if (cnt < 0 || static_cast<size_t>(cnt) * 12 + 8 > buf.size()) return false;
        out.reserve(static_cast<size_t>(cnt));
        for (int32_t i = 0; i < cnt; ++i) {
            size_t o = 8 + static_cast<size_t>(i) * 12;
            ResSaveEntry e;
            e.id = readI32(buf.data() + o);
            e.verdict = readI32(buf.data() + o + 4);
            e.num = readI32(buf.data() + o + 8);
            out.push_back(e);
        }
        return true;
    };

    auto saveBuf = readAllBytes(saveDir + "/resData");
    if (!saveBuf.empty() && parseResBytes(saveBuf)) {
        return true;
    }

    const char* folder = (petSpecies == 1) ? "chicken" : (petSpecies == 2 ? "pig" : "orangutan");
    auto defBuf = readAllBytes(peRoot + "/ini/loadRess/" + folder + "/resData");
    return parseResBytes(defBuf);
}

bool SaveManager::saveArmsData(const std::string& saveDir, const std::array<int32_t, 5>& arms) {
    std::vector<uint8_t> buf(24, 0);
    writeF32(buf, 0, 1.0f);
    for (size_t i = 0; i < 5; ++i) {
        writeI32(buf, 4 + i * 4, arms[i]);
    }
    return writeAllBytes(saveDir + "/armsData", buf.data(), buf.size());
}

bool SaveManager::loadArmsData(const std::string& saveDir, std::array<int32_t, 5>& out) {
    out.fill(0);
    auto buf = readAllBytes(saveDir + "/armsData");
    if (buf.size() < 24) return false;
    float ver = readF32(buf.data());
    if (ver < 1.0f) return false;
    for (size_t i = 0; i < 5; ++i) {
        out[i] = readI32(buf.data() + 4 + i * 4);
    }
    return true;
}

bool SaveManager::saveHomeData(const std::string& saveDir, const std::vector<HomeSaveEntry>& entries) {
    std::vector<uint8_t> buf(8 + entries.size() * 16, 0);
    writeF32(buf, 0, 1.1f);
    writeI32(buf, 4, static_cast<int32_t>(entries.size()));
    for (size_t i = 0; i < entries.size(); ++i) {
        size_t o = 8 + i * 16;
        writeI32(buf, o + 0, entries[i].id);
        writeI32(buf, o + 4, entries[i].x);
        writeI32(buf, o + 8, entries[i].y);
        writeI32(buf, o + 12, entries[i].room);
    }
    return writeAllBytes(saveDir + "/homeData", buf.data(), buf.size());
}

bool SaveManager::loadHomeData(const std::string& saveDir, std::vector<HomeSaveEntry>& out) {
    out.clear();
    auto buf = readAllBytes(saveDir + "/homeData");
    if (buf.size() < 8) return false;
    float ver = readF32(buf.data());
    if (ver < 1.1f) return false;
    int32_t cnt = readI32(buf.data() + 4);
    if (cnt < 0 || static_cast<size_t>(cnt) * 16 + 8 > buf.size()) return false;
    out.reserve(static_cast<size_t>(cnt));
    for (int32_t i = 0; i < cnt; ++i) {
        size_t o = 8 + static_cast<size_t>(i) * 16;
        HomeSaveEntry e;
        e.id = readI32(buf.data() + o);
        e.x = readI32(buf.data() + o + 4);
        e.y = readI32(buf.data() + o + 8);
        e.room = readI32(buf.data() + o + 12);
        out.push_back(e);
    }
    return true;
}

bool SaveManager::saveNsrFile(const std::string& saveDir, const NsrState& state) {
    std::vector<std::string> paths = state.libPaths;
    if (paths.empty()) paths.push_back("dict.bin");
    int32_t nextLibId = static_cast<int32_t>(paths.size()) + 1;
    std::vector<uint8_t> buf(0x38 + paths.size() * 256, 0);
    writeI32(buf, 0x00, 0x0052534E); // "NSR\0"
    writeI32(buf, 0x04, 10);         // version 10
    writeI32(buf, 0x08, nextLibId);
    writeI32(buf, 0x0c, 0x38);       // path table offset
    writeI32(buf, 0x2c, state.contestWordNum);
    writeI32(buf, 0x30, state.schoolWordNum);
    writeI32(buf, 0x34, std::clamp(state.defaultLibId, 1, nextLibId - 1));
    for (size_t i = 0; i < paths.size(); ++i) {
        size_t o = 0x38 + i * 256;
        size_t copyLen = std::min<size_t>(255, paths[i].size());
        std::memcpy(buf.data() + o, paths[i].data(), copyLen);
    }
    return writeAllBytes(saveDir + "/engspirit.nsr", buf.data(), buf.size());
}

bool SaveManager::loadNsrFile(const std::string& saveDir, NsrState& out) {
    out = NsrState{};
    auto buf = readAllBytes(saveDir + "/engspirit.nsr");
    if (buf.size() < 0x38) return false;
    if (std::memcmp(buf.data(), "NSR\0", 4) != 0) return false;
    if (readI32(buf.data() + 0x04) != 10) return false;
    int32_t nextLibId = readI32(buf.data() + 0x08);
    int32_t pathOff = readI32(buf.data() + 0x0c);
    if (nextLibId < 1 || pathOff < 0x38) return false;

    out.contestWordNum = readI32(buf.data() + 0x2c);
    out.schoolWordNum = readI32(buf.data() + 0x30);
    out.defaultLibId = readI32(buf.data() + 0x34);
    out.libPaths.clear();
    for (int32_t i = 1; i < nextLibId; ++i) {
        size_t o = static_cast<size_t>(pathOff) + static_cast<size_t>(i - 1) * 256;
        if (o + 256 > buf.size()) break;
        const char* s = reinterpret_cast<const char*>(buf.data() + o);
        size_t len = strnlen(s, 256);
        out.libPaths.emplace_back(s, len);
    }
    if (out.libPaths.empty()) {
        out.libPaths.push_back("dict.bin");
        out.defaultLibId = 1;
    }
    return true;
}

std::string SaveManager::lsrFileNameForLib(const std::string& libRelPath) {
    if (libRelPath.empty()) return "dict.lsr";
    std::filesystem::path p = fsFromUtf8(libRelPath);
    auto u8 = p.filename().u8string();
    std::string base(u8.begin(), u8.end());
    if (base.empty()) return "dict.lsr";
    size_t dot = base.rfind('.');
    if (dot != std::string::npos) {
        base.replace(dot, base.size() - dot, ".lsr");
    } else {
        base += ".lsr";
    }
    return base;
}

bool SaveManager::saveLsrFile(const std::string& saveDir, int maxWordId,
                              const std::unordered_map<uint32_t, LsrWordState>& states,
                              const std::string& libFileName) {
    if (maxWordId <= 0) return false;
    constexpr int32_t kHdrSize = 0x2c;
    const int32_t wordBytes = maxWordId * 12;
    std::vector<uint8_t> buf(static_cast<size_t>(kHdrSize + wordBytes), 0);

    writeI32(buf, 0x00, 0x0052534C); // "LSR\0"
    writeI32(buf, 0x04, 9);          // version 9
    writeI32(buf, 0x08, kHdrSize);
    writeI32(buf, 0x0c, maxWordId);
    writeI32(buf, 0x10, 0);          // lessonCount
    writeI32(buf, 0x14, 0);          // firstLessonIdx
    writeI32(buf, 0x18, kHdrSize);   // wordOff
    writeI32(buf, 0x1c, wordBytes);  // wordSize
    writeI32(buf, 0x20, kHdrSize + wordBytes); // grpOff
    writeI32(buf, 0x24, 0);          // grpCount
    writeI32(buf, 0x28, 0);          // grpSize

    // Initialize every IdTimeInfo slot with potentialPoints = 1 (LsrFile.c:568)
    for (int id = 1; id <= maxWordId; ++id) {
        size_t o = static_cast<size_t>(kHdrSize + (id - 1) * 12);
        buf[o + 10] = 1;
    }

    for (const auto& [wordId, st] : states) {
        if (wordId < 1 || wordId > static_cast<uint32_t>(maxWordId)) continue;
        size_t o = static_cast<size_t>(kHdrSize) + static_cast<size_t>(wordId - 1) * 12;
        writeU16(buf, o + 0, st.year);
        buf[o + 2] = st.month;
        buf[o + 3] = st.day;
        writeI32(buf, o + 4, st.secOfDay);
        buf[o + 8] = st.practiceNum;
        buf[o + 9] = st.reviewStage;
        buf[o + 10] = static_cast<uint8_t>(st.potentialPoints);
        buf[o + 11] = 0;
    }

    return writeAllBytes(saveDir + "/" + lsrFileNameForLib(libFileName), buf.data(), buf.size());
}

bool SaveManager::loadLsrFile(const std::string& saveDir, int maxWordId,
                              std::unordered_map<uint32_t, LsrWordState>& out,
                              const std::string& libFileName) {
    out.clear();
    auto buf = readAllBytes(saveDir + "/" + lsrFileNameForLib(libFileName));
    if (buf.size() < 0x2c) return false;
    if (std::memcmp(buf.data(), "LSR\0", 4) != 0) return false;
    if (readI32(buf.data() + 0x04) != 9) return false;
    int32_t count = readI32(buf.data() + 0x0c);
    int32_t wordOff = readI32(buf.data() + 0x18);
    if (count <= 0 || wordOff < 0x2c) return false;
    int32_t limit = (maxWordId > 0) ? std::min(count, maxWordId) : count;
    if (static_cast<size_t>(wordOff) + static_cast<size_t>(limit) * 12 > buf.size()) return false;

    for (int32_t id = 1; id <= limit; ++id) {
        size_t o = static_cast<size_t>(wordOff) + static_cast<size_t>(id - 1) * 12;
        LsrWordState st;
        st.year = readU16(buf.data() + o + 0);
        st.month = buf[o + 2];
        st.day = buf[o + 3];
        st.secOfDay = readI32(buf.data() + o + 4);
        st.practiceNum = buf[o + 8];
        st.reviewStage = buf[o + 9];
        st.potentialPoints = static_cast<int8_t>(buf[o + 10]);
        if (st.practiceNum != 0 || st.reviewStage != 0 || st.potentialPoints != 1) {
            out.emplace(static_cast<uint32_t>(id), st);
        }
    }
    return true;
}

bool SaveManager::saveSysEnv(const std::string& saveDir, bool soundOn, int volume) {
    std::vector<uint8_t> buf(16, 0);
    writeI32(buf, 0, soundOn ? 1 : 0);
    writeI32(buf, 4, std::clamp(volume, 0, 128));
    return writeAllBytes(saveDir + "/engspirit.set", buf.data(), buf.size());
}

bool SaveManager::loadSysEnv(const std::string& saveDir, bool& outSoundOn, int& outVolume) {
    auto buf = readAllBytes(saveDir + "/engspirit.set");
    if (buf.size() < 16) return false;
    outSoundOn = (readI32(buf.data() + 0) != 0);
    int vol = readI32(buf.data() + 4);
    if (vol > 0 && vol <= 128) {
        outVolume = vol;
    } else if (vol == 0 && !outSoundOn) {
        outVolume = 0;
    }
    return true;
}

void SaveManager::deleteAllSaveFiles(const std::string& saveDir) {
    std::error_code ec;
    for (const char* name : {"petData", "resData", "armsData", "homeData",
                             "pettask.db", "engspirit.nsr", "dict.lsr"}) {
        std::filesystem::remove(fsFromUtf8(saveDir + "/" + name), ec);
    }
    for (const auto& entry : std::filesystem::directory_iterator(fsFromUtf8(saveDir), ec)) {
        if (entry.is_regular_file() && entry.path().extension() == ".lsr") {
            std::filesystem::remove(entry.path(), ec);
        }
    }
}

} // namespace pe
