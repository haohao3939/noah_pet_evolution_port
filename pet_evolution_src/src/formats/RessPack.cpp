#include "formats/RessPack.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <cstring>
#include <filesystem>
#include <fstream>

namespace pe {

namespace {

std::filesystem::path pathFromUtf8(const std::string& utf8) {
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

} // namespace

bool RessPack::load(const std::string& utf8Path) {
    m_path = utf8Path;
    m_entries.clear();
    m_idToIdx.clear();
    m_itemIdToPicId.clear();
    m_header = RessHeader{};

    std::ifstream in(pathFromUtf8(utf8Path), std::ios::binary);
    if (!in.is_open()) return false;

    uint32_t rawHdr[9] = {};
    in.read(reinterpret_cast<char*>(rawHdr), sizeof(rawHdr));
    if (!in) return false;

    std::memcpy(m_header.magic, &rawHdr[0], 4);
    if (std::memcmp(m_header.magic, "RES\0", 4) != 0) return false;

    m_header.version = rawHdr[1];
    m_header.runtimeFd = rawHdr[2];
    m_header.idCount = rawHdr[3];
    m_header.picIdCount = rawHdr[4];
    m_header.idTableOffset = rawHdr[5];
    m_header.picIndexOffset = rawHdr[6];
    m_header.itemTableOffset = rawHdr[7];
    m_header.pngDataOffset = rawHdr[8];

    if (m_header.version != 1 || m_header.picIdCount > 100000) return false;

    in.seekg(static_cast<std::streamoff>(m_header.picIndexOffset), std::ios::beg);
    m_entries.resize(m_header.picIdCount);
    if (m_header.picIdCount > 0) {
        in.read(reinterpret_cast<char*>(m_entries.data()),
                static_cast<std::streamsize>(m_entries.size() * sizeof(RessPicEntry)));
        if (!in) return false;
    }

    for (size_t i = 0; i < m_entries.size(); ++i) {
        m_idToIdx.emplace(m_entries[i].picId, i);
    }

    if (m_header.idCount > 0 && m_header.idCount < 100000 &&
        m_header.pngDataOffset > m_header.itemTableOffset) {
        const uint32_t tableBytes = m_header.pngDataOffset - m_header.itemTableOffset;
        const uint32_t stride = tableBytes / m_header.idCount;
        if (stride >= 48 && stride * m_header.idCount == tableBytes) {
            std::vector<uint32_t> ids(m_header.idCount);
            in.seekg(static_cast<std::streamoff>(m_header.idTableOffset), std::ios::beg);
            in.read(reinterpret_cast<char*>(ids.data()),
                    static_cast<std::streamsize>(ids.size() * sizeof(uint32_t)));

            std::vector<uint8_t> table(tableBytes);
            in.seekg(static_cast<std::streamoff>(m_header.itemTableOffset), std::ios::beg);
            in.read(reinterpret_cast<char*>(table.data()), static_cast<std::streamsize>(table.size()));

            if (in) {
                for (uint32_t i = 0; i < m_header.idCount; ++i) {
                    uint32_t picId = 0;
                    std::memcpy(&picId, table.data() + static_cast<size_t>(i) * stride + 44, sizeof(uint32_t));
                    if (picId != 0 && hasPic(picId)) {
                        m_itemIdToPicId[ids[i]] = picId;
                    }
                }
            }
        }
    }
    return true;
}

bool RessPack::hasPic(uint32_t picId) const {
    return m_idToIdx.find(picId) != m_idToIdx.end();
}

uint32_t RessPack::findPicIdByItemId(uint32_t itemId) const {
    auto it = m_itemIdToPicId.find(itemId);
    return (it != m_itemIdToPicId.end()) ? it->second : 0;
}

std::vector<uint8_t> RessPack::getPicBytes(uint32_t picId) const {
    auto it = m_idToIdx.find(picId);
    if (it == m_idToIdx.end()) return {};

    const RessPicEntry& e = m_entries[it->second];
    if (e.size == 0 || e.size > 32 * 1024 * 1024) return {};

    std::ifstream in(pathFromUtf8(m_path), std::ios::binary);
    if (!in.is_open()) return {};

    in.seekg(static_cast<std::streamoff>(e.offset), std::ios::beg);
    std::vector<uint8_t> buf(e.size);
    in.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(e.size));
    if (!in) return {};
    return buf;
}

} // namespace pe
