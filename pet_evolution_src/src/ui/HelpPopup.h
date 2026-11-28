#pragma once

#include "formats/IniParser.h"
#include "ui/TextRenderer.h"

#include <SDL.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace pe {

// 1:1 port of T_help (T_help.c) + GraphScrollBar (GraphScrollBar.c)
class HelpPopup {
public:
    bool open(const std::string& helpTxtPath, const std::string& tagUtf8, TextRenderer* text) {
        std::filesystem::path hp(std::u8string_view(
            reinterpret_cast<const char8_t*>(helpTxtPath.data()), helpTxtPath.size()));
        std::ifstream in(hp, std::ios::binary);
        if (!in.is_open()) return false;
        std::ostringstream ss;
        ss << in.rdbuf();
        std::string full = IniFile::gbkToUtf8(ss.str());
        if (full.empty()) return false;

        std::string body;
        bool found = false;
        size_t pos = 0;
        while (pos <= full.size()) {
            size_t eol = full.find('\n', pos);
            size_t next = (eol == std::string::npos) ? full.size() + 1 : eol + 1;
            std::string line = full.substr(pos, (eol == std::string::npos) ? std::string::npos : (eol - pos));
            while (!line.empty() && line.back() == '\r') line.pop_back();

            if (!found) {
                if (line == tagUtf8) {
                    found = true;
                }
            } else {
                if (!line.empty() && line.front() == '[') {
                    break;
                }
                if (!body.empty()) body.push_back('\n');
                body += line;
            }
            pos = next;
        }
        while (!body.empty() && body.back() == '\n') body.pop_back();
        if (!found || body.empty()) return false;

        return openText(body, text);
    }

    bool openText(const std::string& bodyUtf8, TextRenderer* text) {
        m_bodyUtf8 = bodyUtf8;
        m_lines.clear();
        m_scroll = 0;
        m_dragging = false;

        int measuredW = 0, measuredH = 0;
        if (text) {
            text->measureText("测A", 12, true, 0, measuredW, measuredH);
        }
        if (measuredH <= 0) measuredH = 12;
        m_linePitch = measuredH + 3; // T_help.c:205 lineGap = 3
        m_linesPerPage = std::max(1, 166 / m_linePitch);

        auto nextCharLen = [](const std::string& s, size_t idx) -> size_t {
            unsigned char c = static_cast<unsigned char>(s[idx]);
            if ((c & 0x80) == 0) return 1;
            if ((c & 0xE0) == 0xC0) return std::min<size_t>(2, s.size() - idx);
            if ((c & 0xF0) == 0xE0) return std::min<size_t>(3, s.size() - idx);
            if ((c & 0xF8) == 0xF0) return std::min<size_t>(4, s.size() - idx);
            return 1;
        };

        std::string cur;
        size_t i = 0;
        while (i < bodyUtf8.size()) {
            if (bodyUtf8[i] == '\r') {
                ++i;
                continue;
            }
            if (bodyUtf8[i] == '\n') {
                m_lines.push_back(cur);
                cur.clear();
                ++i;
                continue;
            }
            size_t clen = nextCharLen(bodyUtf8, i);
            std::string ch = bodyUtf8.substr(i, clen);
            std::string cand = cur + ch;
            int w = 0, h = 0;
            if (text) text->measureText(cand, 12, true, 0, w, h);
            if (!cur.empty() && w > 269) {
                m_lines.push_back(cur);
                cur = std::move(ch);
            } else {
                cur = std::move(cand);
            }
            i += clen;
        }
        if (!cur.empty() || m_lines.empty()) m_lines.push_back(cur);

        m_maxScroll = std::max(0, static_cast<int>(m_lines.size()) - m_linesPerPage);
        m_open = true;
        return true;
    }

    void close() {
        m_open = false;
        m_dragging = false;
    }

    bool isOpen() const { return m_open; }
    const std::string& bodyUtf8() const { return m_bodyUtf8; }
    int scrollOffset() const { return m_scroll; }
    int maxScroll() const { return m_maxScroll; }

    bool handleKeyDown(SDL_Keycode key) {
        if (!m_open) return false;
        if (key == SDLK_ESCAPE) {
            close();
        } else if (key == SDLK_UP) {
            m_scroll = std::max(0, m_scroll - 1);
        } else if (key == SDLK_DOWN) {
            m_scroll = std::min(m_maxScroll, m_scroll + 1);
        } else if (key == SDLK_PAGEUP) {
            m_scroll = std::max(0, m_scroll - m_linesPerPage);
        } else if (key == SDLK_PAGEDOWN) {
            m_scroll = std::min(m_maxScroll, m_scroll + m_linesPerPage);
        }
        return true;
    }

    bool handleMouseDown(int lx, int ly) {
        if (!m_open) return false;
        if (lx >= 289 && lx < 305 && ly >= 74 && ly < 210) {
            if (m_maxScroll > 0) {
                int thumbY = std::clamp(ly - 8, 74, 194);
                m_scroll = std::clamp(((thumbY - 74) * m_maxScroll + 60) / 120, 0, m_maxScroll);
            }
            m_dragging = true;
        }
        return true;
    }

    bool handleMouseMove(int lx, int ly) {
        if (!m_open) return false;
        (void)lx;
        if (m_dragging && m_maxScroll > 0) {
            int thumbY = std::clamp(ly - 8, 74, 194);
            m_scroll = std::clamp(((thumbY - 74) * m_maxScroll + 60) / 120, 0, m_maxScroll);
        }
        return true;
    }

    bool handleMouseUp(int lx, int ly) {
        if (!m_open) return false;
        if (m_dragging) {
            m_dragging = false;
            return true;
        }
        if (lx >= 287 && lx < 305 && ly >= 7 && ly < 25) {
            close();
            return true;
        }
        if (lx >= 290 && lx < 304 && ly >= 60 && ly < 74) {
            m_scroll = std::max(0, m_scroll - 1);
            return true;
        }
        if (lx >= 290 && lx < 304 && ly >= 210 && ly < 224) {
            m_scroll = std::min(m_maxScroll, m_scroll + 1);
            return true;
        }
        return true;
    }

    bool handleMouseWheel(int deltaY) {
        if (!m_open) return false;
        if (deltaY != 0) {
            int step = (deltaY > 0) ? -1 : 1;
            m_scroll = std::clamp(m_scroll + step, 0, m_maxScroll);
        }
        return true;
    }

    void render(SDL_Renderer* renderer, TextRenderer* text, SDL_Texture* bgTex, SDL_Texture* sliderTex) const {
        if (!m_open || !renderer) return;
        SDL_Rect full{0, 0, 320, 240};
        if (bgTex) SDL_RenderCopy(renderer, bgTex, nullptr, &full);

        if (text) {
            SDL_Rect clip{19, 59, 269, 166};
            SDL_RenderSetClipRect(renderer, &clip);
            const SDL_Color yellow{250, 255, 0, 255};
            int y = 59;
            for (int idx = m_scroll; idx < static_cast<int>(m_lines.size()) && y < 59 + 166; ++idx) {
                const std::string& line = m_lines[static_cast<size_t>(idx)];
                if (!line.empty()) {
                    text->drawText(renderer, line, 19, y, 12, yellow, true, 0, false);
                }
                y += m_linePitch;
            }
            SDL_RenderSetClipRect(renderer, nullptr);
        }

        if (sliderTex) {
            int thumbY = 74 + (m_maxScroll > 0 ? (m_scroll * 120) / m_maxScroll : 0);
            SDL_Rect sdst{289, thumbY, 16, 16};
            SDL_RenderCopy(renderer, sliderTex, nullptr, &sdst);
        }
    }

private:
    bool m_open = false;
    bool m_dragging = false;
    std::string m_bodyUtf8;
    std::vector<std::string> m_lines;
    int m_linePitch = 15;
    int m_linesPerPage = 11;
    int m_scroll = 0;
    int m_maxScroll = 0;
};

} // namespace pe
