#include "editor/include/asset_browser.h"
#include "runtime/resource/asset_registry/asset_registry.h"
#include <stb_image.h>
#include <algorithm>
#include <memory>

namespace Piccolo
{
    const AssetBrowserState::Thumbnail* AssetBrowserState::thumbnail(const AssetRecord& record,
                                                                     const std::filesystem::path& file, int frame)
    {
        auto it = m_thumbnails.find(record.id);
        if (it == m_thumbnails.end() || it->second.fingerprint != record.fingerprint)
        {
            if (frame == m_decodeFrame) return nullptr;
            m_decodeFrame = frame;
            if (it == m_thumbnails.end())
            {
                if (m_thumbnails.size() == 128)
                {
                    auto oldest = std::min_element(m_thumbnails.begin(), m_thumbnails.end(), [](const auto& a, const auto& b) {
                        return a.second.lastFrame < b.second.lastFrame;
                    });
                    // All slots are on screen. Do not evict and re-decode every frame.
                    if (oldest->second.lastFrame >= frame - 1) return nullptr;
                    m_thumbnails.erase(oldest);
                }
                it = m_thumbnails.try_emplace(record.id).first;
            }
            auto& entry = it->second;
            auto& image = entry.pixels;
            entry.fingerprint = record.fingerprint;
            image.width = image.height = 0;
            const auto name = file.string();
            int w, h, channels;
            // Bound transient stb allocations as well as the retained thumbnails.
            if (stbi_info(name.c_str(), &w, &h, &channels) && w > 0 && h > 0 && int64_t(w) * h <= 16 * 1024 * 1024)
            {
                std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> rgba(stbi_load(name.c_str(), &w, &h, &channels, 4), stbi_image_free);
                if (rgba && w > 0 && h > 0)
                {
                    const int largest = std::max({w, h, Thumbnail::extent});
                    image.width = std::max(1, int(int64_t(w) * Thumbnail::extent / largest));
                    image.height = std::max(1, int(int64_t(h) * Thumbnail::extent / largest));
                    for (int y = 0; y < image.height; ++y)
                        for (int x = 0; x < image.width; ++x)
                        {
                            const int sx = int((2 * x + 1) * int64_t(w) / (2 * image.width));
                            const int sy = int((2 * y + 1) * int64_t(h) / (2 * image.height));
                            std::copy_n(rgba.get() + 4 * (size_t(sy) * w + sx), 4, image.rgba.data() + 4 * (y * image.width + x));
                        }
                }
            }
        }
        it->second.lastFrame = frame;
        return it->second.pixels.width ? &it->second.pixels : nullptr;
    }
}
