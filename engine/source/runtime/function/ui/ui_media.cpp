#include "runtime/function/ui/ui_media.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <stb_image.h>

#include <algorithm>
#include <cstring>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace Piccolo
{
    namespace
    {
        struct Image
        {
            std::unique_ptr<ImTextureData> texture;
            std::optional<std::filesystem::file_time_type> stamp;
            int checked_frame = -1;
        };

        struct MediaCache
        {
            std::map<std::filesystem::path, Image> images;
            std::map<std::filesystem::path, ImFont*> fonts;
            std::vector<std::unique_ptr<ImTextureData>> retired;
            int swept_frame = -1;
        };

        std::map<ImGuiContext*, MediaCache>& mediaCaches()
        {
            static std::map<ImGuiContext*, MediaCache> caches;
            return caches;
        }

        void unregisterTexture(ImTextureData* texture)
        {
            ImGui::GetPlatformIO().Textures.find_erase(texture);
            ImGui::UnregisterUserTexture(texture);
        }

        void shutdownMedia(ImGuiContext* context, ImGuiContextHook* hook)
        {
            auto& cache = *static_cast<MediaCache*>(hook->UserData);
            for (auto& entry : cache.images)
                if (entry.second.texture)
                    unregisterTexture(entry.second.texture.get());
            for (auto& texture : cache.retired)
                unregisterTexture(texture.get());
            mediaCaches().erase(context);
        }

        MediaCache& media()
        {
            auto* context = ImGui::GetCurrentContext();
            auto [entry, inserted] = mediaCaches().try_emplace(context);
            if (inserted)
            {
                ImGuiContextHook hook;
                hook.Type = ImGuiContextHookType_Shutdown;
                hook.Callback = shutdownMedia;
                hook.UserData = &entry->second;
                ImGui::AddContextHook(context, &hook);
            }
            return entry->second;
        }

        ImTextureData* imageTexture(const std::filesystem::path& file)
        {
            auto& cache = media();
            const int frame = ImGui::GetFrameCount();
            if (cache.swept_frame != frame)
            {
                cache.swept_frame = frame;
                auto& retired = cache.retired;
                retired.erase(std::remove_if(retired.begin(), retired.end(), [](const auto& texture) {
                    if (texture->Status != ImTextureStatus_Destroyed)
                        return false;
                    unregisterTexture(texture.get());
                    return true;
                }), retired.end());
            }

            auto& entry = cache.images[file];
            if (entry.checked_frame == frame)
                return entry.texture.get();
            entry.checked_frame = frame;
            std::error_code error;
            const auto stamp = std::filesystem::last_write_time(file, error);
            if (error)
            {
                entry.stamp.reset();
                return entry.texture.get();
            }
            if (entry.stamp == stamp)
                return entry.texture.get();
            entry.stamp = stamp;

            int width = 0, height = 0;
            const auto filename = file.string();
            std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
                stbi_load(filename.c_str(), &width, &height, nullptr, STBI_rgb_alpha), stbi_image_free);
            if (!pixels || width <= 0 || height <= 0 || width > std::numeric_limits<int>::max() / 4 / height)
                return entry.texture.get();

            auto replacement = std::make_unique<ImTextureData>();
            replacement->Create(ImTextureFormat_RGBA32, width, height);
            std::memcpy(replacement->GetPixels(), pixels.get(), replacement->GetSizeInBytes());
            if (entry.texture)
            {
                // Keep it registered until the backend has released its in-flight resources.
                cache.retired.push_back(std::move(entry.texture));
                cache.retired.back()->WantDestroyNextFrame = true;
            }
            ImGui::RegisterUserTexture(replacement.get());
            entry.texture = std::move(replacement);
            return entry.texture.get();
        }
    }

    void drawUIImage(const std::filesystem::path& file, Vector2 pos, Vector2 size, float slice, UIColor tint, float scale)
    {
        if (file.empty() || size.x <= 0 || size.y <= 0 || (tint & IM_COL32_A_MASK) == 0)
            return;
        auto* texture = imageTexture(file);
        if (!texture)
            return;

        auto* draw = ImGui::GetForegroundDrawList();
        const auto ref = texture->GetTexRef();
        const float right = pos.x + size.x, bottom = pos.y + size.y;
        if (!(slice > 0 && 2 * slice < std::min(texture->Width, texture->Height)))
        {
            draw->AddImage(ref, {pos.x, pos.y}, {right, bottom}, {0, 0}, {1, 1}, tint);
            return;
        }

        const float u = slice / texture->Width, v = slice / texture->Height;
        const float us[] = {0, u, 1 - u, 1}, vs[] = {0, v, 1 - v, 1};
        const float dx = std::min(slice * scale, size.x * .5f), dy = std::min(slice * scale, size.y * .5f);
        const float xs[] = {pos.x, pos.x + dx, right - dx, right};
        const float ys[] = {pos.y, pos.y + dy, bottom - dy, bottom};
        draw->PushTexture(ref);
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < 3; ++x)
                draw->AddImage(ref, {xs[x], ys[y]}, {xs[x + 1], ys[y + 1]},
                               {us[x], vs[y]}, {us[x + 1], vs[y + 1]}, tint);
        draw->PopTexture();
    }

    UIFontScope::UIFontScope(const std::filesystem::path& file)
    {
        ImFont* font = ImGui::GetDefaultFont();
        if (!file.empty())
        {
            auto* atlas = ImGui::GetIO().Fonts;
            auto& fonts = media().fonts;
            auto entry = fonts.find(file);
            if (entry == fonts.end() && !atlas->Locked)
            {
                ImFontConfig config;
                config.Flags |= ImFontFlags_NoLoadError;
                auto* loaded = atlas->AddFontFromFileTTF(file.string().c_str(), font->LegacySize, &config);
                entry = fonts.emplace(file, loaded).first;
            }
            if (entry != fonts.end() && entry->second)
                font = entry->second;
        }
        if (font != ImGui::GetFont())
        {
            ImGui::PushFont(font, 0.0f);
            m_pushed = true;
        }
    }

    UIFontScope::~UIFontScope()
    {
        if (m_pushed)
            ImGui::PopFont();
    }
}
