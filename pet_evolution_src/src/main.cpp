#include "game/App.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

std::string findWorkspaceRoot(const char* argv0) {
    namespace fs = std::filesystem;
    std::vector<fs::path> candidates;
#ifdef _WIN32
    wchar_t modPath[MAX_PATH] = {};
    if (GetModuleFileNameW(nullptr, modPath, MAX_PATH) > 0) {
        fs::path exeDir = fs::path(modPath).parent_path();
        if (!exeDir.empty()) {
            candidates.push_back(exeDir);
            candidates.push_back(exeDir.parent_path());
            candidates.push_back(exeDir.parent_path().parent_path());
        }
    }
#endif
    candidates.push_back(fs::current_path());
    if (argv0 && *argv0) {
        fs::path exeDir = fs::path(argv0).parent_path();
        if (!exeDir.empty()) {
            candidates.push_back(exeDir);
            candidates.push_back(exeDir.parent_path());
            candidates.push_back(exeDir.parent_path().parent_path());
        }
    }
    candidates.push_back(fs::current_path().parent_path());

    for (const auto& c : candidates) {
        if (c.empty()) continue;
        std::error_code ec;
        if (fs::exists(c / "assets" / "pe" / "ini" / "1.ini", ec)) {
            auto canon = fs::weakly_canonical(c, ec);
            auto u8 = canon.empty() ? c.u8string() : canon.u8string();
            return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
        }
    }
    auto u8 = fs::current_path().u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    pe::AppOptions opts;
    opts.rootDir = findWorkspaceRoot(argc > 0 ? argv[0] : nullptr);

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--smoke-test") {
            opts.smokeTest = true;
        } else if (arg == "--skip-intro") {
            opts.skipIntro = true;
        } else if (arg == "--map") {
            opts.startOnMap = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                opts.startMapId = std::atoi(argv[++i]);
            }
        } else if (arg == "--scale" && i + 1 < argc) {
            opts.initialScale = std::atoi(argv[++i]);
        } else if (arg == "--root" && i + 1 < argc) {
            opts.rootDir = argv[++i];
        }
    }

    std::cout << "[Boot] Workspace root: " << opts.rootDir << "\n";
    pe::App app(std::move(opts));
    return app.run();
}
