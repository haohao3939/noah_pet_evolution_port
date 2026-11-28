#include "formats/NwfPlayer.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <SDL_image.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>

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

uint16_t readU16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t readU32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

} // namespace

NwfPlayer::~NwfPlayer() {
    close();
}

void NwfPlayer::close() {
    for (SDL_Texture* t : m_slides) {
        if (t) SDL_DestroyTexture(t);
    }
    m_slides.clear();
    m_page = 0;
}

bool NwfPlayer::open(SDL_Renderer* renderer, const std::string& utf8Path) {
    close();
    if (!renderer || utf8Path.empty()) return false;

    std::ifstream in(fsFromUtf8(utf8Path), std::ios::binary | std::ios::ate);
    if (!in.is_open()) {
        std::cerr << "[NWF] Failed to open: " << utf8Path << "\n";
        return false;
    }
    auto sz = in.tellg();
    if (sz <= 0x60) {
        std::cerr << "[NWF] File too small: " << utf8Path << "\n";
        return false;
    }
    in.seekg(0, std::ios::beg);
    std::vector<uint8_t> data(static_cast<size_t>(sz));
    in.read(reinterpret_cast<char*>(data.data()), sz);
    if (!in) return false;

    static constexpr char kMagic[] = "NEPLAYERV1.00";
    if (std::memcmp(data.data(), kMagic, 13) != 0) {
        std::cerr << "[NWF] Invalid magic in: " << utf8Path << "\n";
        return false;
    }

    uint32_t resOff = readU32(data.data() + 0x55);
    if (static_cast<size_t>(resOff) + 6 > data.size()) {
        std::cerr << "[NWF] Invalid resOff in: " << utf8Path << "\n";
        return false;
    }

    uint16_t count = readU16(data.data() + resOff);
    if (count == 0 || static_cast<size_t>(resOff) + 2 + static_cast<size_t>(count + 1) * 4 > data.size()) {
        std::cerr << "[NWF] Invalid resource table in: " << utf8Path << "\n";
        return false;
    }

    static constexpr uint8_t kPngSig[8] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};

    for (uint16_t i = 0; i < count; ++i) {
        size_t absStart = static_cast<size_t>(readU32(data.data() + resOff + 2 + i * 4));
        size_t absEnd = static_cast<size_t>(readU32(data.data() + resOff + 2 + (i + 1) * 4));
        if (absEnd > data.size() || absStart >= absEnd) continue;

        size_t pngStart = absStart;
        if (absStart + 6 + 8 <= absEnd && std::memcmp(data.data() + absStart + 6, kPngSig, 8) == 0) {
            pngStart = absStart + 6;
        } else {
            bool found = false;
            for (size_t k = absStart; k + 8 <= absEnd; ++k) {
                if (std::memcmp(data.data() + k, kPngSig, 8) == 0) {
                    pngStart = k;
                    found = true;
                    break;
                }
            }
            if (!found) continue;
        }

        size_t pngLen = absEnd - pngStart;
        SDL_RWops* rw = SDL_RWFromConstMem(data.data() + pngStart, static_cast<int>(pngLen));
        if (!rw) continue;
        SDL_Surface* surf = IMG_Load_RW(rw, 1);
        if (!surf) continue;
        SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surf);
        SDL_FreeSurface(surf);
        if (tex) {
            m_slides.push_back(tex);
        }
    }

    m_page = 0;
    if (m_slides.empty()) {
        std::cerr << "[NWF] No PNG slides decoded in: " << utf8Path << "\n";
        return false;
    }
    return true;
}

bool NwfPlayer::nextPage() {
    if (m_slides.empty()) return false;
    if (m_page + 1 >= m_slides.size()) {
        close();
        return false;
    }
    ++m_page;
    return true;
}

void NwfPlayer::prevPage() {
    if (m_page > 0) {
        --m_page;
    }
}

void NwfPlayer::render(SDL_Renderer* renderer, int logicalW, int logicalH) const {
    if (!renderer || m_page >= m_slides.size() || !m_slides[m_page]) return;
    SDL_Rect dst{0, 0, logicalW, logicalH};
    SDL_RenderCopy(renderer, m_slides[m_page], nullptr, &dst);
}

} // namespace pe
