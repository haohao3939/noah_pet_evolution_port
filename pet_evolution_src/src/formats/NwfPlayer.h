#pragma once

#include <SDL.h>
#include <cstddef>
#include <string>
#include <vector>

namespace pe {

class NwfPlayer {
public:
    NwfPlayer() = default;
    ~NwfPlayer();

    NwfPlayer(const NwfPlayer&) = delete;
    NwfPlayer& operator=(const NwfPlayer&) = delete;

    bool open(SDL_Renderer* renderer, const std::string& utf8Path);
    void close();

    bool isOpen() const { return !m_slides.empty(); }
    bool nextPage();
    void prevPage();
    void render(SDL_Renderer* renderer, int logicalW, int logicalH) const;

    size_t currentPage() const { return m_page; }
    size_t pageCount() const { return m_slides.size(); }

private:
    std::vector<SDL_Texture*> m_slides;
    size_t m_page = 0;
};

} // namespace pe
