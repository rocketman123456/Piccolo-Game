#pragma once
#include <filesystem>
#include <string>

namespace Narusaka
{
    struct Launch
    {
        std::filesystem::path config;
        std::string window;
        const char* title;
        const char* saveFolder;
        void (*registerFeatures)();
    };
    int runGame(const Launch& launch);
}
