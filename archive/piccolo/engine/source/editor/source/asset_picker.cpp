#include "editor/include/asset_picker.h"
#include "editor/include/editor_file_service.h"

#include <algorithm>
#include <cstring>
#include <imgui.h>

namespace Piccolo
{
    const std::string* drawAssetPicker(const AssetRegistry& index, const char* assetType,
                                       const std::string& value, bool allowEmpty)
    {
        const std::string* choice = nullptr;
        const auto* target = index.resolve(value);
        const auto& current = target ? target->path : value;
        const auto slash = current.find_last_of("/\\");
        const char* preview = current.empty() ? "(none)" : current.c_str() + (slash == std::string::npos ? 0 : slash + 1);
        const auto assign = [&](const AssetRecord& record) {
            const auto& ref = index.storageError().empty() ? record.reference : record.path;
            if (ref != value) choice = &ref;
        };
        if (ImGui::BeginCombo("##asset", preview, ImGuiComboFlags_HeightLarge))
        {
            static thread_local ImGuiTextFilter filter;
            if (ImGui::IsWindowAppearing())
            {
                filter.Clear();
                ImGui::SetKeyboardFocusHere();
            }
            filter.Draw("##filter", -1);
            if (allowEmpty && !value.empty() && ImGui::Selectable("Clear reference"))
            {
                static const std::string empty;
                choice = &empty;
            }
            bool found = false;
            for (const auto& path : index.assetsOfType(assetType))
            {
                if (!filter.PassFilter(path.c_str())) continue;
                found = true;
                if (ImGui::Selectable(path.c_str(), path == current)) assign(*index.find(path));
            }
            if (!found) ImGui::TextDisabled("No matching %s assets", assetType);
            ImGui::EndCombo();
        }
        else
        {
            if (ImGui::BeginDragDropTarget())
            {
                const auto* data = ImGui::GetDragDropPayload();
                if (data && data->IsDataType(assetDragPayload) && data->DataSize > 1 &&
                    std::memchr(data->Data, 0, data->DataSize) == static_cast<const char*>(data->Data) + data->DataSize - 1)
                {
                    const auto* asset = index.resolveTyped(static_cast<const char*>(data->Data), assetType);
                    if (asset && ImGui::AcceptDragDropPayload(assetDragPayload)) assign(*asset);
                }
                ImGui::EndDragDropTarget();
            }
            if (!value.empty()) ImGui::SetItemTooltip("%s\n%s", current.c_str(), value.c_str());
        }
        return choice;
    }

    const std::string* EditorFileService::drawDependencies(const std::string& path) const
    {
        const auto& index = registry();
        const auto* asset = index.find(path);
        if (!asset) return nullptr;
        const auto& users = index.users(path);
        if (!asset->missing.empty() || !asset->error.empty())
        {
            ImGui::TextColored({1.f, .55f, .35f, 1.f}, "Asset issues: %zu", asset->missing.size() + !asset->error.empty());
            ImGui::SameLine();
        }
        if (!ImGui::CollapsingHeader("Dependency inspector")) return nullptr;
        const std::string* selected = nullptr;
        ImGui::TextWrapped("%s", asset->path.c_str());
        ImGui::TextDisabled("%s  /  %s", asset->type.c_str(), asset->id.c_str());
        if (index.storageError().empty())
        {
            ImGui::SameLine();
            if (ImGui::SmallButton("Copy ID")) ImGui::SetClipboardText(asset->reference.c_str());
        }
        else ImGui::TextWrapped("%s", index.storageError().c_str());
        if (!asset->error.empty()) ImGui::TextWrapped("%s", asset->error.c_str());
        if (ImGui::BeginTable("##neighbors", 3, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchSame))
        {
            auto column = [&](const char* title, const auto& links) {
                ImGui::TableNextColumn();
                ImGui::TextDisabled("%s (%zu)", title, links.size());
                ImGui::BeginChild(title, {0, ImGui::GetTextLineHeightWithSpacing() * 3.8f});
                if (links.empty()) ImGui::TextDisabled("None");
                for (const auto& link : links)
                {
                    const auto* other = index.find(link);
                    if (!other) { ImGui::TextColored({1.f, .55f, .35f, 1.f}, "! %s", link.c_str()); continue; }
                    ImGui::PushID(link.c_str());
                    const auto slash = link.find_last_of('/');
                    if (ImGui::Selectable(link.c_str() + (slash == link.npos ? 0 : slash + 1))) selected = &other->path;
                    ImGui::SetItemTooltip("Browse %s", link.c_str());
                    ImGui::PopID();
                }
                ImGui::EndChild();
            };
            ImGui::TableSetupColumn("Used by", ImGuiTableColumnFlags_WidthStretch, 1.f);
            ImGui::TableSetupColumn("Selected", ImGuiTableColumnFlags_WidthStretch, .8f);
            ImGui::TableSetupColumn("References", ImGuiTableColumnFlags_WidthStretch, 1.f);
            column("Used by", users);
            ImGui::TableNextColumn();
            ImGui::TextDisabled("Selected");
            const auto pos = ImGui::GetCursorScreenPos();
            const float width = ImGui::GetContentRegionAvail().x;
            const float mid = pos.y + ImGui::GetTextLineHeightWithSpacing() * 1.6f;
            auto* draw = ImGui::GetWindowDrawList();
            const auto edge = ImGui::GetColorU32(ImGuiCol_CheckMark);
            const float pad = std::min(width * .18f, 15.f);
            draw->AddLine({pos.x, mid}, {pos.x + width, mid}, edge, 1.5f);
            draw->AddTriangleFilled({pos.x + width, mid}, {pos.x + width - 5, mid - 3}, {pos.x + width - 5, mid + 3}, edge);
            draw->AddRectFilled({pos.x + pad, mid - 12}, {pos.x + width - pad, mid + 12}, ImGui::GetColorU32(ImGuiCol_FrameBg), 4);
            draw->AddRect({pos.x + pad, mid - 12}, {pos.x + width - pad, mid + 12}, edge, 4);
            draw->PushClipRect({pos.x + pad + 2, mid - 12}, {pos.x + width - pad - 2, mid + 12}, true);
            const auto slash = path.find_last_of('/');
            draw->AddText({pos.x + pad + 3, mid - ImGui::GetFontSize() * .5f}, ImGui::GetColorU32(ImGuiCol_Text),
                          path.c_str() + (slash == path.npos ? 0 : slash + 1));
            draw->PopClipRect();
            ImGui::Dummy({width, ImGui::GetTextLineHeightWithSpacing() * 3.8f});
            ImGui::SetItemTooltip("%s", path.c_str());
            column("References", asset->dependencies);
            ImGui::EndTable();
        }
        return selected;
    }
}
