#pragma once
#include "editor/include/editor_asset_tool.h"
#include "editor/include/editor_history.h"
#include "person_preview.h"
#include "runtime/core/meta/json.h"
#include <filesystem>
#include <string>
#include <vector>

namespace Narusaka
{
    class PersonEditor final : public Piccolo::EditorAssetTool
    {
    public:
        explicit PersonEditor(std::filesystem::path root) : project(std::move(root)) {}
        const char* title() const override { return "Character Studio"; }
        const char* assetType() const override { return "person"; }
        const char* publishMessage() const override
        {
            return "Character published. Linked instances refresh automatically.";
        }
        bool supports(const Piccolo::GObject& object) const override;
        void openAsset(const std::string& path) override;
        bool draw(unsigned int dock) override;
        void focusDraft() override;
        bool dirty() const override { return m_history.modified(); }
        bool focused() const override { return m_focused; }
        bool previewReady() const { return m_preview.ready() && m_error.empty() && !m_pending; }

    private:
        void load(const std::string& name);
        void preview();
        Json run(const char* action);
        void drawHeader();
        void drawFields();
        bool drawFooter();
        void choice(const char* key, const char* caption);
        void swatches(const char* key, const char* caption);
        void slider(const char* key, const char* caption, const char* format = "%d%%");
        void accessories();
        void outfits();
        void change(const std::string& key, const Json& value, unsigned gesture = 0);
        void apply(const std::string& key, const Json& value);
        const char* label(const Json& value) const;

        const std::filesystem::path project;
        struct Edit
        {
            std::string key;
            Json before, after;
            bool empty() const { return before == after; }
            bool merge(const Edit& next)
            {
                if (key != next.key) return false;
                after = next.after;
                return true;
            }
        };
        Piccolo::EditHistory<Edit> m_history;
        PersonPreview m_preview;
        size_t m_section {};
        bool m_focus {}, m_focused {}, m_discard {};
        bool m_pending {}, m_motion_dirty {};
        std::string m_source, m_error, m_status;
        char m_name[49] {};
        Json m_catalog, m_colors;
        Json::object m_look;
        std::vector<std::string> m_assets;
    };
}
