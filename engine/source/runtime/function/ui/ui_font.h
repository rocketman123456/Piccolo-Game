#pragma once

#include "runtime/resource/config_manager/config_manager.h"

#include <filesystem>
#include <imgui.h>

namespace Piccolo
{
    inline void loadUIFont(const ConfigManager& config, float size)
    {
        auto*      fonts = ImGui::GetIO().Fonts;
        const auto load  = [fonts, size](const std::filesystem::path& path) {
            std::error_code error;
            if (!std::filesystem::is_regular_file(path, error))
                return false;
            ImFontConfig options;
            options.MergeMode = !fonts->Fonts.empty();
            return fonts->AddFontFromFileTTF(path.string().c_str(), size, &options) != nullptr;
        };

        const auto& font = config.getEditorFontPath();
        if (font.filename() == "PiccoloEditorFont.TTF")
            load(font.parent_path() / "Roboto-Medium.ttf");
        if (fonts->Fonts.empty() && !load(font))
        {
            ImFontConfig fallback;
            fallback.SizePixels = size;
            fonts->AddFontDefault(&fallback);
        }

        // The packaged Noto Sans SC subset covers GB2312 level 1 and the game's dialogue.
        // Older asset directories may only have a system CJK font available.
        if (!load(config.getRootFolder() / "resource/NotoSansSC-Subset.ttf"))
        {
            for (const auto* path : {"/System/Library/Fonts/Hiragino Sans GB.ttc", "C:/Windows/Fonts/msyh.ttc",
                                     "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"})
                if (load(path))
                    break;
        }
    }
} // namespace Piccolo
