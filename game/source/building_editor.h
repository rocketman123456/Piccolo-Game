#pragma once
#include "building_preview.h"
#include "editor/include/editor_asset_tool.h"
#include "editor/include/editor_history.h"
#include "runtime/core/meta/json.h"
#include <filesystem>
#include "room_editor.h"

namespace Narusaka
{
    class BuildingEditor final : public Piccolo::EditorAssetTool
    {
    public:
        enum class Kind { Building, Environment };
        explicit BuildingEditor(std::filesystem::path root, Kind kind = Kind::Building) :
            project(std::move(root)), environment(kind == Kind::Environment), rooms(project) {}
        const char* title() const override { return environment ? "Environment Studio" : "Building Studio"; }
        const char* assetType() const override { return environment ? "environment" : "building"; }
        const char* publishMessage() const override { return layoutMode ? rooms.publishMessage() : m_status.c_str(); }
        bool supports(const Piccolo::GObject& object) const override;
        void openAsset(const std::string& path) override;
        void openInstance(const std::string& path,const std::string& name) override;
        const RoomState* playDraft() const { return layoutMode ? rooms.playDraft() : nullptr; }
        void setSceneContext(const std::string& url, bool busy) override;
        bool reloadPublishedScene() const override { return !layoutMode && m_reload; }
        bool draw(unsigned int dock) override;
        void focusDraft() override;
        bool dirty() const override { return layoutMode ? rooms.dirty() : m_history.modified(); }
        bool focused() const override { return m_focused; }
        bool previewReady() const override { return layoutMode ? rooms.previewReady() : m_preview.ready() && !m_pending; }

    private:
        struct Draft
        {
            Json spec;
            std::string name;
        };
        struct Edit
        {
            Draft before, after;
            bool empty() const { return before.spec == after.spec && before.name == after.name; }
            bool merge(const Edit& edit) { after = edit.after; return true; }
        };
        void apply(const Draft& draft);
        void change(const std::string& key, Json value, unsigned gesture = 0);
        void load(const std::string& source);
        Json run(const char* action);
        void header();
        void fields();
        bool footer();
        bool affectsScene() const;
        const std::filesystem::path project;
        const bool environment;
        void editLayout(const std::string& target);
        RoomEditor rooms;
        bool layoutMode=false;
        std::string instance;
        Piccolo::EditHistory<Edit> m_history;
        BuildingPreview m_preview;
        Draft m_draft;
        Json m_fields, m_targets, m_presets;
        std::string m_source, m_label, m_scope, m_group, m_version, m_scene, m_error, m_status;
        bool m_focus {}, m_focused {}, m_pending {}, m_discard {}, m_busy {}, m_reload {};
    };
}
