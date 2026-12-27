#pragma once
#include "inventory.h"
namespace Piccolo { class GameCanvas; struct UIRect; }
namespace Narusaka
{
    inline constexpr const char* icons[]={"hoe","axe","pick","can","turnip_seed","carrot_seed","turnip","carrot","wood","stone","apron","soup",
        "tomato_seed","corn_seed","cabbage_seed","pumpkin_seed","tomato","corn","cabbage","pumpkin"};
    inline const CropSpec* cropFor(const std::string& id)
    {
        for (const auto& c:crops) if (id==icons[c.produce]) return &c;
        return nullptr;
    }
    inline constexpr const char* categories[]={"tool","seed","crop","material","equipment","food"};
    inline constexpr const char* categoryNames[]={"工具","种子","作物","材料","装备","料理"};
    bool parseCatalog(const Json& data,std::vector<ItemDef>& result,std::string& error);
    void drawItemIcon(Piccolo::GameCanvas& canvas,Piccolo::UIRect rect,const std::string& icon);
}
