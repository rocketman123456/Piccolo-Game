#include "material_preview.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <stb_image.h>
#include <algorithm>
#include <cmath>

namespace Piccolo
{
    namespace
    {
        float linear(float s) { return s <= .04045f ? s / 12.92f : std::pow((s + .055f) / 1.055f, 2.4f); }
        unsigned char display(float x)
        {
            x = std::max(x, 0.f);
            x /= 1.f + x;
            return static_cast<unsigned char>(255.f * (x <= .0031308f ? x * 12.92f : 1.055f * std::pow(x, 1.f / 2.4f) - .055f) + .5f);
        }
    }

    Vector4 MaterialPreview::Image::sample(float u, float v) const
    {
        const int x = std::min(int((u - std::floor(u)) * width), width - 1);
        const int y = std::clamp(int(v * height), 0, height - 1);
        const auto* p = pixel.data() + 4 * (y * width + x);
        return Vector4(p[0], p[1], p[2], p[3]) * (1.f / 255.f);
    }

    bool MaterialPreview::render(const AssetManager& assets, const MaterialRes& mat, float yaw, std::string& error)
    {
        error.clear();
        const Image* maps[materialMaps.size()] {};
        for (size_t i = 0; i < materialMaps.size(); ++i)
        {
            const auto& ref = mat.*materialMaps[i].file;
            if (ref.empty()) continue;
            const auto path = assets.getFullPath(ref);
            std::error_code ec;
            const auto stamp = std::filesystem::last_write_time(path, ec);
            auto& img = m_images[path];
            if (ec || img.pixel.empty() || img.time != stamp)
            {
                int w, h, channels;
                std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> src(
                    stbi_load(path.string().c_str(), &w, &h, &channels, 4), stbi_image_free);
                if (!src) { error = "Cannot decode texture: " + ref; return false; }
                // Do not retain full-resolution production textures for a thumbnail.
                img.width = std::min(w, size * 4);
                img.height = std::min(h, size * 4);
                img.pixel.resize(4 * img.width * img.height);
                for (int y = 0; y < img.height; ++y)
                    for (int x = 0; x < img.width; ++x)
                    {
                        const size_t sx = size_t(x) * w / img.width, sy = size_t(y) * h / img.height;
                        std::copy_n(src.get() + 4 * (sy * w + sx), 4, img.pixel.data() + 4 * (y * img.width + x));
                    }
                img.time = stamp;
            }
            maps[i] = &img;
        }
        for (auto it = m_images.begin(); it != m_images.end(); )
            if (std::find(std::begin(maps), std::end(maps), &it->second) == std::end(maps)) it = m_images.erase(it);
            else ++it;

        constexpr float pi = 3.141592654f;
        const Vector3 light = Vector3(-.46f, .64f, .72f).normalisedCopy();
        const Vector3 half = (light + Vector3(0, 0, 1)).normalisedCopy();
        const float grazing = std::pow(1.f - half.z, 5.f);
        const Vector4 white {1, 1, 1, 1};
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
            {
                const float nx = (2.f * x + 1 - size) / (size * .94f), ny = (size - 2.f * y - 1) / (size * .94f);
                const float z2 = 1 - nx * nx - ny * ny;
                const float bg = ((x / 12 + y / 12) % 2) ? .065f : .035f;
                Vector3 color {bg, bg, bg};
                if (z2 > 0)
                {
                    Vector3 n {nx, ny, std::sqrt(z2)};
                    const float u = .5f + std::atan2(nx, n.z) / (2 * pi) + yaw / 360.f;
                    const float v = std::acos(n.y) / pi;
                    const auto base = maps[0] ? maps[0]->sample(u, v) : white;
                    const auto& tint = mat.m_base_color_factor;
                    const Vector3 albedo {linear(base.x) * tint.x, linear(base.y) * tint.y, linear(base.z) * tint.z};
                    if (mat.m_unlit_blend)
                    {
                        const float alpha = base.w * tint.w;
                        color = 2.49f * alpha * albedo + (1 - alpha) * color;
                    }
                    else
                    {
                        if (maps[2])
                        {
                            const auto map = maps[2]->sample(u, v);
                            const Vector3 t = Vector3(n.z, 0, -n.x).normalisedCopy();
                            n = (t * ((2 * map.x - 1) * mat.m_normal_scale) + n.crossProduct(t) * ((2 * map.y - 1) * mat.m_normal_scale) + n * (2 * map.z - 1)).normalisedCopy();
                        }
                        const auto mr = maps[1] ? maps[1]->sample(u, v) : white;
                        const float ao = maps[3] ? 1.f + mat.m_occlusion_strength * (maps[3]->sample(u, v).x - 1.f) : 1.f;
                        const float rough = std::max(.045f, mr.y * mat.m_roughness_factor);
                        const float metal = mr.z * mat.m_metallic_factor;
                        const float nl = std::max(0.f, n.dotProduct(light)), nv = std::max(.001f, n.z), nh = std::max(0.f, n.dotProduct(half));
                        const float a = rough * rough, a2 = a * a, q = nh * nh * (a2 - 1.f) + 1.f;
                        const float distribution = a2 / (pi * q * q);
                        const float k = (rough + 1.f) * (rough + 1.f) / 8.f;
                        const float visibility = 1.f / (4.f * (nv * (1-k) + k) * (nl * (1-k) + k));
                        const Vector3 f0 = Vector3(.04f, .04f, .04f) * (1.f - metal) + albedo * metal;
                        const Vector3 f = f0 + (1.f - f0) * grazing;
                        const Vector3 diffuse = albedo * (1.f - metal) * (1.f - f);
                        color = (diffuse * (1.f / pi) + f * (distribution * visibility)) * (nl * 3.2f)
                              + (diffuse * .15f + f0 * (.12f + .12f * n.y)) * ao;
                        if (mat.m_self_lit && maps[4])
                        {
                            const auto glow = maps[4]->sample(u, v);
                            const Vector3 emission = Vector3(glow.x, glow.y, glow.z) * mat.m_emissive_factor;
                            if (emission.x > 0 || emission.y > 0 || emission.z > 0) color = emission;
                        }
                    }
                }
                auto* p = &m_pixels[4 * (y * size + x)];
                p[0] = display(color.x); p[1] = display(color.y); p[2] = display(color.z); p[3] = 255;
            }
        return true;
    }
}
