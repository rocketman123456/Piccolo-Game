#pragma once
#include "room_panel.h"

namespace Narusaka
{
    class RoomEditor
    {
    public:
        explicit RoomEditor(const std::filesystem::path& game) : assets(game/"asset") {}
        void open(const std::string& building,const std::string& scene);
        bool dirty() const;
        void focusDraft() { discard=true; }
        bool draw(bool& visible);
        bool previewReady() const { return !draft.room.id.empty(); }
        const Room& room() const { return draft.room; }
        const RoomState* playDraft() const { return dirty() && catalog.validate(draft.room,draft.layout).empty() ? &draft : nullptr; }
        const char* publishMessage() const { return "建筑与布置已发布，下次试玩生效。"; }
    private:
        void choose(const Room& room);
        bool publish(bool asTemplate);
        std::filesystem::path assets;
        RoomCatalog catalog;
        RoomState original,draft;
        RoomPanel panel;
        std::string status;
        char name[80] {};
        bool discard=false;
    };
}
