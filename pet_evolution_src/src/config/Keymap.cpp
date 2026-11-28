#include "config/Keymap.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <cctype>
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

std::string trim(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    size_t e = s.size();
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::string toLower(std::string s) {
    for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

} // namespace

void Keymap::loadDefaults() {
    m_keyToAction.clear();
    m_keyToAction[SDLK_UP] = KeyAction::Up;
    m_keyToAction[SDLK_DOWN] = KeyAction::Down;
    m_keyToAction[SDLK_LEFT] = KeyAction::Left;
    m_keyToAction[SDLK_RIGHT] = KeyAction::Right;
    m_keyToAction[SDLK_RETURN] = KeyAction::Enter;
    m_keyToAction[SDLK_KP_ENTER] = KeyAction::Enter;
    m_keyToAction[SDLK_ESCAPE] = KeyAction::Escape;
    m_keyToAction[SDLK_F1] = KeyAction::Menu;
    m_keyToAction[SDLK_F2] = KeyAction::Sound;
    m_keyToAction[SDLK_EQUALS] = KeyAction::VolUp;
    m_keyToAction[SDLK_MINUS] = KeyAction::VolDown;
    m_keyToAction[SDLK_PAGEUP] = KeyAction::PageUp;
    m_keyToAction[SDLK_PAGEDOWN] = KeyAction::PageDown;
    m_keyToAction[SDLK_F12] = KeyAction::Power;
    // Convenient WASD aliases for PC play
    m_keyToAction[SDLK_w] = KeyAction::Up;
    m_keyToAction[SDLK_s] = KeyAction::Down;
    m_keyToAction[SDLK_a] = KeyAction::Left;
    m_keyToAction[SDLK_d] = KeyAction::Right;
    m_keyToAction[SDLK_SPACE] = KeyAction::Enter;
}

bool Keymap::loadFromFile(const std::string& path) {
    loadDefaults();
    std::ifstream in(fsFromUtf8(path));
    if (!in.is_open()) {
        return false;
    }

    std::string line;
    int parsedCount = 0;
    while (std::getline(in, line)) {
        auto hashPos = line.find('#');
        std::string comment;
        if (hashPos != std::string::npos) {
            comment = trim(line.substr(hashPos + 1));
            line = line.substr(0, hashPos);
        }
        auto colonPos = line.find(':');
        if (colonPos == std::string::npos) continue;
        std::string k = trim(line.substr(0, colonPos));
        std::string v = trim(line.substr(colonPos + 1));
        if (k.rfind("col-", 0) != 0 || v.empty()) continue;

        if (v.size() >= 2 && ((v.front() == '"' && v.back() == '"') || (v.front() == '\'' && v.back() == '\''))) {
            v = v.substr(1, v.size() - 2);
        }
        SDL_Keycode kc = parseQKeyName(v);
        KeyAction act = parseCommentAction(comment, v);
        if (kc != SDLK_UNKNOWN && act != KeyAction::None) {
            m_keyToAction[kc] = act;
            ++parsedCount;
        }
    }
    return parsedCount > 0;
}

KeyAction Keymap::mapKeycode(SDL_Keycode key) const {
    auto it = m_keyToAction.find(key);
    return it == m_keyToAction.end() ? KeyAction::None : it->second;
}

SDL_Keycode Keymap::parseQKeyName(const std::string& name) {
    const std::string n = toLower(name);
    if (n == "up") return SDLK_UP;
    if (n == "down") return SDLK_DOWN;
    if (n == "left") return SDLK_LEFT;
    if (n == "right") return SDLK_RIGHT;
    if (n == "ret" || n == "return") return SDLK_RETURN;
    if (n == "esc" || n == "escape") return SDLK_ESCAPE;
    if (n == "f1") return SDLK_F1;
    if (n == "f2") return SDLK_F2;
    if (n == "f12") return SDLK_F12;
    if (n == "equal") return SDLK_EQUALS;
    if (n == "minus") return SDLK_MINUS;
    if (n == "pgup") return SDLK_PAGEUP;
    if (n == "pgdn") return SDLK_PAGEDOWN;
    return SDLK_UNKNOWN;
}

KeyAction Keymap::parseCommentAction(const std::string& comment, const std::string& keyName) {
    const std::string c = toLower(comment);
    if (c == "up") return KeyAction::Up;
    if (c == "down") return KeyAction::Down;
    if (c == "left") return KeyAction::Left;
    if (c == "right") return KeyAction::Right;
    if (c == "enter") return KeyAction::Enter;
    if (c == "escape") return KeyAction::Escape;
    if (c == "menu") return KeyAction::Menu;
    if (c == "sound") return KeyAction::Sound;
    if (c == "vol+") return KeyAction::VolUp;
    if (c == "vol-") return KeyAction::VolDown;
    if (c == "page up") return KeyAction::PageUp;
    if (c == "page down") return KeyAction::PageDown;
    if (c == "power") return KeyAction::Power;

    const std::string k = toLower(keyName);
    if (k == "up") return KeyAction::Up;
    if (k == "down") return KeyAction::Down;
    if (k == "left") return KeyAction::Left;
    if (k == "right") return KeyAction::Right;
    if (k == "ret") return KeyAction::Enter;
    if (k == "esc") return KeyAction::Escape;
    if (k == "f1") return KeyAction::Menu;
    if (k == "f2") return KeyAction::Sound;
    if (k == "equal") return KeyAction::VolUp;
    if (k == "minus") return KeyAction::VolDown;
    if (k == "pgup") return KeyAction::PageUp;
    if (k == "pgdn") return KeyAction::PageDown;
    if (k == "f12") return KeyAction::Power;
    return KeyAction::None;
}

const char* Keymap::actionName(KeyAction action) {
    switch (action) {
        case KeyAction::Up: return "Up";
        case KeyAction::Down: return "Down";
        case KeyAction::Left: return "Left";
        case KeyAction::Right: return "Right";
        case KeyAction::Enter: return "Enter";
        case KeyAction::Escape: return "Escape";
        case KeyAction::Menu: return "Menu";
        case KeyAction::Sound: return "Sound";
        case KeyAction::VolUp: return "Vol+";
        case KeyAction::VolDown: return "Vol-";
        case KeyAction::PageUp: return "PageUp";
        case KeyAction::PageDown: return "PageDown";
        case KeyAction::Power: return "Power";
        default: return "None";
    }
}

} // namespace pe
