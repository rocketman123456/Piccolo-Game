#pragma once

#include "runtime/resource/res_type/data/material.h"

#include <array>

namespace Piccolo
{
    class AssetManager;

    struct MaterialMapSlot
    {
        const char* key;
        std::string MaterialRes::* file;
    };
    inline constexpr std::array<MaterialMapSlot, 5> materialMaps {{
        {"base_colour_texture_file", &MaterialRes::m_base_colour_texture_file},
        {"metallic_roughness_texture_file", &MaterialRes::m_metallic_roughness_texture_file},
        {"normal_texture_file", &MaterialRes::m_normal_texture_file},
        {"occlusion_texture_file", &MaterialRes::m_occlusion_texture_file},
        {"emissive_texture_file", &MaterialRes::m_emissive_texture_file}}};

    // Resolve a saved material, or substitute the editor's draft for the root document.
    // URLs in the result remain authored references, including stable asset IDs.
    bool resolveMaterial(const AssetManager& assets, const std::string& url, const Json* draft,
                         MaterialRes& result, std::string& error);
}
