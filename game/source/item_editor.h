#pragma once
#include "editor/include/editor_asset_tool.h"
#include "item_catalog.h"

namespace Narusaka
{
    class ItemEditor final : public Piccolo::EditorAssetTool
    {
    public:
        explicit ItemEditor(std::filesystem::path root):root(std::move(root)) {}
        const char* title() const override { return "Item Studio"; }
        const char* assetType() const override { return "items"; }
        bool supports(const Piccolo::GObject&) const override { return false; }
        void openAsset(const std::string&) override;
        bool focused() const override { return active; }
        bool dirty() const override { return modified; }
        void focusDraft() override { m_visible=focus=true; }
        bool draw(unsigned int dock) override;
        const char* publishMessage() const override { return "物品和北山剧情已发布，重新试玩生效"; }
        bool previewReady() const override { return drew && m_visible && !items.empty(); }
    private:
        bool publish();
        std::filesystem::path root;
        std::vector<ItemDef> items;
        Json original;
        std::string status;
        char query[96]{};
        int selected=0,filter=0;
        bool active=false,modified=false,focus=false,drew=false;
    };
}
