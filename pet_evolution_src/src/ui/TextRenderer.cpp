#include "ui/TextRenderer.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <cstring>
#include <vector>

namespace pe {

namespace {

#ifdef _WIN32
std::wstring utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) return {};
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (wlen <= 0) return {};
    std::wstring w(static_cast<size_t>(wlen), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), w.data(), wlen);
    return w;
}

HFONT createUiFont(int fontSize, bool bold) {
    return CreateFontW(
        -std::max(8, fontSize), 0, 0, 0,
        bold ? FW_BOLD : FW_NORMAL,
        FALSE, FALSE, FALSE,
        GB2312_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        NONANTIALIASED_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE,
        L"SimSun");
}
#endif

std::string makeKey(const std::string& utf8, int fontSize, SDL_Color c, bool bold, int maxWidth) {
    return std::to_string(fontSize) + "|" + (bold ? "1|" : "0|") +
           std::to_string(maxWidth) + "|" + std::to_string(c.r) + "," +
           std::to_string(c.g) + "," + std::to_string(c.b) + "|" + utf8;
}

} // namespace

TextRenderer::~TextRenderer() {
    clear();
}

void TextRenderer::clear() {
    for (auto& kv : m_cache) {
        if (kv.second.tex) {
            SDL_DestroyTexture(kv.second.tex);
        }
    }
    m_cache.clear();
}

void TextRenderer::measureText(const std::string& utf8, int fontSize, bool bold,
                               int maxWidth, int& outW, int& outH) {
    outW = 0;
    outH = 0;
    if (utf8.empty()) return;
#ifdef _WIN32
    std::wstring wide = utf8ToWide(utf8);
    if (wide.empty()) return;
    HDC hdc = CreateCompatibleDC(nullptr);
    if (!hdc) return;
    HFONT font = createUiFont(fontSize, bold);
    HGDIOBJ oldFont = SelectObject(hdc, font);

    RECT rc{0, 0, maxWidth > 0 ? maxWidth : 0, 0};
    UINT flags = DT_CALCRECT | DT_NOPREFIX | DT_LEFT;
    if (maxWidth > 0) flags |= DT_WORDBREAK | DT_EDITCONTROL;
    else flags |= DT_SINGLELINE;

    DrawTextW(hdc, wide.c_str(), static_cast<int>(wide.size()), &rc, flags);
    outW = std::max(0L, rc.right - rc.left);
    outH = std::max(0L, rc.bottom - rc.top);

    SelectObject(hdc, oldFont);
    DeleteObject(font);
    DeleteDC(hdc);
#else
    (void)fontSize;
    (void)bold;
    (void)maxWidth;
#endif
}

const TextRenderer::CachedGlyph& TextRenderer::getOrBuild(
    SDL_Renderer* renderer, const std::string& utf8,
    int fontSize, SDL_Color color, bool bold, int maxWidth) {
    static const CachedGlyph kEmpty{};
    if (!renderer || utf8.empty()) return kEmpty;

    std::string key = makeKey(utf8, fontSize, color, bold, maxWidth);
    auto it = m_cache.find(key);
    if (it != m_cache.end()) return it->second;

    CachedGlyph glyph;
#ifdef _WIN32
    std::wstring wide = utf8ToWide(utf8);
    if (!wide.empty()) {
        HDC hdc = CreateCompatibleDC(nullptr);
        if (hdc) {
            HFONT font = createUiFont(fontSize, bold);
            HGDIOBJ oldFont = SelectObject(hdc, font);

            RECT rc{0, 0, maxWidth > 0 ? maxWidth : 0, 0};
            UINT flags = DT_NOPREFIX | DT_LEFT;
            if (maxWidth > 0) flags |= DT_WORDBREAK | DT_EDITCONTROL;
            else flags |= DT_SINGLELINE;

            DrawTextW(hdc, wide.c_str(), static_cast<int>(wide.size()), &rc, flags | DT_CALCRECT);
            int w = std::max(1, static_cast<int>(rc.right - rc.left) + 2);
            int h = std::max(1, static_cast<int>(rc.bottom - rc.top) + 2);
            if (maxWidth > 0 && w < maxWidth) {
                rc.right = std::min(w, maxWidth);
            }

            BITMAPINFO bmi{};
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = w;
            bmi.bmiHeader.biHeight = -h; // top-down
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;

            void* bits = nullptr;
            HBITMAP bmp = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
            if (bmp && bits) {
                HGDIOBJ oldBmp = SelectObject(hdc, bmp);
                std::memset(bits, 0, static_cast<size_t>(w * h * 4));
                SetBkMode(hdc, TRANSPARENT);
                SetTextColor(hdc, RGB(255, 255, 255));
                RECT drawRc{0, 0, w, h};
                DrawTextW(hdc, wide.c_str(), static_cast<int>(wide.size()), &drawRc, flags);
                GdiFlush();

                auto* px = static_cast<uint32_t*>(bits);
                const uint32_t rgb = (static_cast<uint32_t>(color.r) << 16) |
                                     (static_cast<uint32_t>(color.g) << 8) |
                                     static_cast<uint32_t>(color.b);
                const int total = w * h;
                for (int i = 0; i < total; ++i) {
                    uint32_t v = px[i];
                    uint32_t lum = std::max({(v >> 16) & 0xFFu, (v >> 8) & 0xFFu, v & 0xFFu});
                    uint32_t a = (lum * static_cast<uint32_t>(color.a)) / 255u;
                    px[i] = (a << 24) | rgb;
                }

                SDL_Texture* tex = SDL_CreateTexture(
                    renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
                if (tex) {
                    SDL_UpdateTexture(tex, nullptr, bits, w * 4);
                    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
                    glyph.tex = tex;
                    glyph.w = w;
                    glyph.h = h;
                }

                SelectObject(hdc, oldBmp);
                DeleteObject(bmp);
            }

            SelectObject(hdc, oldFont);
            DeleteObject(font);
            DeleteDC(hdc);
        }
    }
#endif

    auto [insIt, ok] = m_cache.emplace(std::move(key), glyph);
    return insIt->second;
}

void TextRenderer::drawText(SDL_Renderer* renderer, const std::string& utf8, int x, int y,
                            int fontSize, SDL_Color color, bool bold,
                            int maxWidth, bool centerX) {
    if (!renderer || utf8.empty()) return;
    const CachedGlyph& g = getOrBuild(renderer, utf8, fontSize, color, bold, maxWidth);
    if (!g.tex) return;
    int drawX = centerX ? (x - g.w / 2) : x;
    SDL_Rect dst{drawX, y, g.w, g.h};
    SDL_RenderCopy(renderer, g.tex, nullptr, &dst);
}

} // namespace pe
