#pragma once

#include <SDL.h>
#include <string>
#include <unordered_map>

namespace pe {

class TextRenderer {
public:
    TextRenderer() = default;
    ~TextRenderer();

    TextRenderer(const TextRenderer&) = delete;
    TextRenderer& operator=(const TextRenderer&) = delete;

    void clear();

    void drawText(SDL_Renderer* renderer, const std::string& utf8, int x, int y,
                  int fontSize, SDL_Color color, bool bold = false,
                  int maxWidth = 0, bool centerX = false);

    void measureText(const std::string& utf8, int fontSize, bool bold,
                     int maxWidth, int& outW, int& outH);

private:
    struct CachedGlyph {
        SDL_Texture* tex = nullptr;
        int w = 0;
        int h = 0;
    };

    const CachedGlyph& getOrBuild(SDL_Renderer* renderer, const std::string& utf8,
                                  int fontSize, SDL_Color color, bool bold, int maxWidth);

    std::unordered_map<std::string, CachedGlyph> m_cache;
};

} // namespace pe
