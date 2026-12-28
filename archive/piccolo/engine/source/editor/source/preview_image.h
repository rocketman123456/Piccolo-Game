#pragma once

#include <imgui_internal.h>
#include <cstring>

namespace Piccolo
{
    // ImGui 1.92 repacks its atlas as glyphs arrive. Retain the allocation ID, never the UVs or a texture pointer.
    class PreviewImage
    {
    public:
        PreviewImage() = default;
        PreviewImage(const PreviewImage&) = delete;
        PreviewImage& operator=(const PreviewImage&) = delete;
        ~PreviewImage()
        {
            if (m_atlas && ImGui::GetCurrentContext() && ImGui::GetIO().Fonts == m_atlas && m_id != ImFontAtlasRectId_Invalid)
                m_atlas->RemoveCustomRect(m_id);
        }

        void draw(const void* rgba, int size, float side, bool& changed)
        {
            auto* atlas = ImGui::GetIO().Fonts;
            if (m_atlas != atlas) { m_atlas = atlas; m_id = ImFontAtlasRectId_Invalid; }
            atlas->TexPixelsUseColors = true;
            ImFontAtlasRect rect;
            if (m_id == ImFontAtlasRectId_Invalid || !atlas->GetCustomRect(m_id, &rect))
            {
                m_id = atlas->AddCustomRect(size, size, &rect);
                if (m_id == ImFontAtlasRectId_Invalid) { ImGui::TextDisabled("Preview atlas is full"); return; }
                changed = true;
            }
            auto* tex = atlas->TexData;
            if (tex->Format != ImTextureFormat_RGBA32) { ImGui::TextDisabled("Preview requires an RGBA atlas"); return; }
            if (changed)
            {
                for (int y = 0; y < size; ++y)
                    std::memcpy(tex->GetPixelsAt(rect.x, rect.y + y), static_cast<const unsigned char*>(rgba) + 4 * y * size, 4 * size);
                ImFontAtlasTextureBlockQueueUpload(atlas, tex, rect.x, rect.y, size, size);
                changed = false;
            }
            ImGui::Image(atlas->TexRef, {side, side}, rect.uv0, rect.uv1);
        }
    private:
        ImFontAtlas* m_atlas {};
        ImFontAtlasRectId m_id {ImFontAtlasRectId_Invalid};
    };
}
