#pragma once

#include <SDL.h>
#include <string>
#include <unordered_map>

namespace pe {

enum class KeyAction {
    None = 0,
    Up,
    Down,
    Left,
    Right,
    Enter,
    Escape,
    Menu,
    Sound,
    VolUp,
    VolDown,
    PageUp,
    PageDown,
    Power,
};

struct KeyBinding {
    std::string yamlKey;
    std::string hwComment;
    SDL_Keycode keycode = SDLK_UNKNOWN;
    KeyAction action = KeyAction::None;
};

class Keymap {
public:
    bool loadFromFile(const std::string& path);
    void loadDefaults();

    KeyAction mapKeycode(SDL_Keycode key) const;
    const std::unordered_map<SDL_Keycode, KeyAction>& bindings() const { return m_keyToAction; }
    static const char* actionName(KeyAction action);

private:
    static SDL_Keycode parseQKeyName(const std::string& name);
    static KeyAction parseCommentAction(const std::string& comment, const std::string& keyName);

    std::unordered_map<SDL_Keycode, KeyAction> m_keyToAction;
};

} // namespace pe
