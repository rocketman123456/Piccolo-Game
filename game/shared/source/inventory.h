#pragma once
#include "runtime/core/meta/json.h"
#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace Piccolo { class StoryRuntime; }
namespace Narusaka
{
    enum Item : int { Hoe,Axe,Pick,Can,TurnipSeed,CarrotSeed,Turnip,Carrot,Wood,Stone,Apron,Soup,
                      TomatoSeed,CornSeed,CabbageSeed,PumpkinSeed,Tomato,Corn,Cabbage,Pumpkin,Empty=-1 };
    struct CropSpec { Item produce,seed; int refill; float seconds; const char* model; };
    inline constexpr CropSpec crops[]={
        {Turnip,TurnipSeed,8,5,"FarmTurnip"},{Carrot,CarrotSeed,6,8,"FarmCarrot"},
        {Tomato,TomatoSeed,4,6,"FarmTomato"},
        {Corn,CornSeed,4,10,"FarmCorn"},
        {Cabbage,CabbageSeed,4,7,"FarmCabbage"},
        {Pumpkin,PumpkinSeed,4,12,"FarmPumpkin"}
    };
    struct ItemDef
    {
        std::string id,name,category,description,icon;
        int limit=1,price=0,durability=0,grant=0;
        std::string crop;
        // Gameplay rules from the catalog.
        // action: hoe | chop | mine | water — what the held tool does to a plot.
        // recipe: catalog ids consumed to produce one of this item.
        std::string action;
        std::vector<std::string> recipe;
    };
    struct Stack
    {
        Item item=Empty;
        int quantity=0,quality=0,durability=0;
    };
    struct Reservation { int slot=-1,quantity=0; };
    struct Inventory
    {
        static constexpr int belt=8, page=24, maximum=48;
        static constexpr int storage=maximum, sale=storage+page;
        std::vector<ItemDef> defs;
        std::array<Stack,maximum> slots {};
        std::array<Stack,page> chest {};
        std::array<Reservation,4> tray {};
        Stack equipped;
        int capacity=page,selected=0;
        bool locked=true;
        bool load(const std::filesystem::path& path,std::string& error);
        int count(Item item) const;
        int price(Stack stack) const;
        bool add(Stack stack);
        bool remove(int index,int quantity);
        void refillBelt(int index,Item item);
        // 0..47 backpack, 48..71 storage, 72..75 sale reservations.
        Stack display(int index) const;
        bool move(int from,int to,int quantity);
        bool quick(int index,bool storage,bool selling);
        void gather(int index);
        void sort();
        bool reserve(int row,int quantity);
        int total() const;
        bool sell(Piccolo::StoryRuntime& story);
        bool craft(Item output,Piccolo::StoryRuntime& story);
        bool transfer(int from,int to,int quantity,bool storing,bool selling,Piccolo::StoryRuntime& story);
        Json snapshot() const;
        bool restore(const Json& data);
    };
}
