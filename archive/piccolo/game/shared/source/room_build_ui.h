#pragma once
#include "room_construction.h"
#include "runtime/function/ui/ui_document.h"
#include <string>
#include <vector>

namespace Narusaka
{
    // One document serves both the grid planner and the navigable action list used
    // by the furnishing workspace. Rows are filtered by the caller; every row is
    // reachable with keyboard, pad or pointer.
    class RoomBuildUI
    {
    public:
        enum Action { None, Cancel, Save, Furnish, More };
        // "id" is the locale key; tests address rows by it instead of counting Down presses.
        struct Row { std::string text; int key; bool enabled=true; std::string id; };
        bool open(const RoomCatalog&,RoomState&,bool grid);
        void key(int key);
        bool canUndo() const { return !undo.empty(); }
        bool canRedo() const { return !redo.empty(); }
        bool modified() const { return cells!=initial; }
        bool compile() { return RoomGrid(draft->room).compile(*catalog,draft->room,cells); }
        // Navigable list: the caller supplies rows and later reads the activated key.
        void rows(std::vector<Row> items,const std::string& heading);
        bool menuOpen() const { return !rows_.empty(); }
        bool menuKey(int key);
        // Clears and returns the row activated since the last call (0 when none).
        int takeCommand();
        std::vector<std::string> actionIds() const;
        // Activates the row whose id matches; false when the list has no such (enabled) row.
        bool selectAction(const std::string& id);
        Action draw(Piccolo::Vector2 origin,Piccolo::Vector2 size,const std::string& notice);
    private:
        Piccolo::UIDocument ui;
        const RoomCatalog* catalog=nullptr;
        RoomState* draft=nullptr;
        std::string cells,initial,keys,heading;
        std::vector<std::string> undo,redo;
        std::vector<Row> rows_;
        int command=0,cursor=0;
        int layer=0,previousX=-1,previousY=-1;
        bool wall=false,marked=false,planner=false;
        char paint='W';
        Action action=None;
        void checkpoint();
        void stroke();
        void paintTo(int x,int y);
        int cursorX=0,cursorY=0;
        void plan(Piccolo::GameCanvas&,Piccolo::UIRect);
        void palette(Piccolo::GameCanvas&,Piccolo::UIRect);
        void list();
        void choose(int index);
        void undoStep();
        void redoStep();
        void shell();
        void clear();
    };
}
