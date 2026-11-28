#include "formats/NfbiPack.h"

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

std::filesystem::path nfbiPathFromUtf8(const std::string& utf8) {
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

bool NfbiPack::load(const std::string& utf8Path) {
    m_path = utf8Path;
    m_count = 0;
    m_offsets.clear();

    std::ifstream in(nfbiPathFromUtf8(utf8Path), std::ios::binary);
    if (!in.is_open()) return false;

    char magic[4] = {};
    uint32_t version = 0;
    uint32_t count = 0;
    in.read(magic, 4);
    in.read(reinterpret_cast<char*>(&version), sizeof(version));
    in.read(reinterpret_cast<char*>(&count), sizeof(count));
    if (!in) return false;

    if (std::memcmp(magic, "NFBI", 4) != 0 || version != 1 || count > 200000) {
        return false;
    }

    m_count = count;
    m_offsets.resize(static_cast<size_t>(m_count) + 1);
    in.read(reinterpret_cast<char*>(m_offsets.data()),
            static_cast<std::streamsize>(m_offsets.size() * sizeof(uint32_t)));
    if (!in) {
        m_count = 0;
        m_offsets.clear();
        return false;
    }
    return true;
}

int32_t NfbiPack::entryLength(uint32_t index) const {
    if (index >= m_count || index + 1 >= m_offsets.size()) return -1;
    if (m_offsets[index + 1] < m_offsets[index]) return -1;
    return static_cast<int32_t>(m_offsets[index + 1] - m_offsets[index]);
}

std::vector<uint8_t> NfbiPack::getEntryBytes(uint32_t index) const {
    int32_t len = entryLength(index);
    if (len <= 0 || len > 32 * 1024 * 1024) return {};

    std::ifstream in(nfbiPathFromUtf8(m_path), std::ios::binary);
    if (!in.is_open()) return {};

    in.seekg(static_cast<std::streamoff>(m_offsets[index]), std::ios::beg);
    std::vector<uint8_t> buf(static_cast<size_t>(len));
    in.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(len));
    if (!in) return {};
    return buf;
}

} // namespace pe
