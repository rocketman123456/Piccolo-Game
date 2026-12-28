#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>

namespace Piccolo
{
    struct AssetRecord;

    class AssetBrowserState
    {
    public:
        struct Thumbnail
        {
            static constexpr int extent = 24;
            int width {}, height {};
            std::array<unsigned char, extent * extent * 4> rgba {};
        };
        // A miss decodes at most one visible file per frame. Failures are cached until its content changes.
        const Thumbnail* thumbnail(const AssetRecord& record, const std::filesystem::path& file, int frame);
        std::string type, movePath, moveId, moveFingerprint, moveError;
        std::array<char, 1024> destination {};
    private:
        struct Entry { Thumbnail pixels; std::string fingerprint; int lastFrame {}; };
        std::unordered_map<std::string, Entry> m_thumbnails;
        int m_decodeFrame {-1};
    };
}
