#include "core/Application.h"
#include <filesystem>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include <iostream>
#include <string_view>

int main(int argc, char** argv) {
    try {
        namespace fs = std::filesystem;
#ifdef _WIN32
        // Avoid the ANSI code page when the checkout path contains Chinese.
        wchar_t path[32768];
        auto len = GetModuleFileNameW(nullptr, path, 32768);
        if (!len || len >= 32768) throw std::runtime_error("Invalid executable path");
        auto dir = fs::path(path).parent_path();
#else
        auto dir = fs::absolute(argv[0]).parent_path();
#endif
        if (fs::exists(dir/"shaders/core/preview.vert")) fs::current_path(dir);
        return fw::Application().run(argc > 1 && std::string_view(argv[1]) == "--smoke");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
