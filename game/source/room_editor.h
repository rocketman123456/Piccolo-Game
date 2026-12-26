#pragma once
#include "editor/include/editor_asset_tool.h"
#include "room_panel.h"

namespace Narusaka
{
    class RoomEditor final : public Piccolo::EditorAssetTool
    {
    public:
        explicit RoomEditor(const std::filesystem::path& game) : assets(game/"asset") {}
        const char* title() const override { return "Room Studio"; }
        const char* assetType() const override { return "room"; }
        bool supports(const Piccolo::GObject& object) const override;
        void openAsset(const std::string& path) override;
        void openInstance(const std::string&,const std::string& name) override;
        bool focused() const override { return focus; }
        bool dirty() const override;
        void focusDraft() override { m_visible=activate=discard=true; }
        bool draw(unsigned dock) override;
        bool previewReady() const override { return !draft.room.id.empty(); }
        const RoomState* playDraft() const { return dirty() && catalog.validate(draft.room,draft.layout).empty() ? &draft : nullptr; }
        const char* publishMessage() const override { return "室内布置已发布，下次试玩生效。"; }
        void setSceneContext(const std::string& url,bool) override { scene=url; }
    private:
        void choose(const Room& room);
        bool publish(bool asTemplate);
        std::filesystem::path assets;
        RoomCatalog catalog;
        RoomState original,draft;
        RoomPanel panel;
        std::string status,scene;
        char name[80] {};
        bool focus=false,activate=false,discard=false;
    };
}
