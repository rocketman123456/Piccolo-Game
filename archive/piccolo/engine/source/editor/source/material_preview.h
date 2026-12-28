#pragma once

#include "runtime/resource/asset_manager/material_asset.h"
#include <cstdint>
#include <filesystem>
#include <map>
#include <vector>

namespace Piccolo
{
    // CPU renderer shared by the editor and no-window tests. Pixels are RGBA8.
    class MaterialPreview
    {
    public:
        static constexpr int size = 144;
        bool render(const AssetManager& assets, const MaterialRes& material, float yaw, std::string& error);
        const auto& pixels() const { return m_pixels; }

    private:
        struct Image
        {
            int width {}, height {};
            std::vector<unsigned char> pixel;
            std::filesystem::file_time_type time;
            Vector4 sample(float u, float v) const;
        };
        std::map<std::filesystem::path, Image> m_images;
        std::array<unsigned char, size * size * 4> m_pixels {};
    };
}
