#include "item_catalog.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>

namespace Narusaka
{
    bool parseCatalog(const Json& data,std::vector<ItemDef>& result,std::string& error)
    {
        std::vector<ItemDef> parsed;
        std::set<std::string> ids;
        error="物品表缺少内置物品";
        if (data.array_items().size()<std::size(icons)) return false;
        constexpr int types[]={0,0,0,0,1,1,2,2,3,3,4,5,1,1,1,1,2,2,2,2};
        for (const auto& row:data.array_items())
        {
            const auto i=parsed.size();
            ItemDef d;
            d.id=row["id"].string_value(); d.name=row["name"].string_value();
            d.description=row["description"].string_value(); d.icon=row["icon"].string_value();
            d.category=row["category"].string_value(); d.crop=row["crop"].string_value();
            error="物品第 "+std::to_string(i+1)+" 行：标识重复、无效或修改了内置类型";
            if (d.id.empty() || d.id.size()>64 || d.id.front()<'a' || d.id.front()>'z' ||
                d.id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")!=std::string::npos || !ids.insert(d.id).second ||
                (i<std::size(icons) && (icons[i]!=d.id || categories[types[i]]!=d.category))) return false;
            error=d.id+"：请检查名称、描述、图标和分类";
            if (d.name.empty() || d.description.empty() || std::find(std::begin(icons),std::end(icons),d.icon)==std::end(icons) ||
                std::find(std::begin(categories),std::end(categories),d.category)==std::end(categories)) return false;
            if (i>=std::size(icons) && d.category!="seed" && d.category!="crop" && d.category!="material")
            { error=d.id+"：新增物品仅支持种子、作物和材料"; return false; }
            auto number=[&](const char* key,int& out,int low,int high) {
                const auto& v=row[key];
                if (!row.object_items().count(key) && low==0) return true;
                auto n=v.number_value();
                if (!v.is_number() || n<low || n>high || std::floor(n)!=n) { error=d.id+"：数值越界 "+key; return false; }
                out=int(n);
                return true;
            };
            bool tool=d.category=="tool",seed=d.category=="seed";
            if (!number("limit",d.limit,1,tool || d.category=="equipment" ? 1 : 999) ||
                !number("price",d.price,0,tool || seed ? 0 : 100000) || !number("grant",d.grant,0,999) ||
                !number("durability",d.durability,tool?1:0,tool?9999:0)) return false;
            error=d.id+"：种子必须关联可种植的作物，其他物品不能关联作物";
            if ((row.object_items().count("crop") && !row["crop"].is_string()) ||
                (seed ? !cropFor(d.crop) : !d.crop.empty())) return false;
            error=d.id+"：工具动作必须是 hoe/chop/mine/water 之一";
            if (tool!=bool(row.object_items().count("action"))) return false;
            if (tool)
            {
                d.action=row["action"].string_value();
                if (!row["action"].is_string() || (d.action!="hoe" && d.action!="chop" && d.action!="mine" && d.action!="water"))
                    return false;
            }
            error=d.id+"：配方必须是物品标识数组";
            if (row.object_items().count("recipe"))
            {
                if ((i!=Soup && i!=Apron) || row["recipe"].array_items().empty()) return false;
                for (const auto& input:row["recipe"].array_items())
                {
                    if (!input.is_string()) return false;
                    d.recipe.push_back(input.string_value());
                }
            }
            parsed.push_back(std::move(d));
        }
        for (const auto& def:parsed) for (const auto& input:def.recipe)
            if (input==def.id || !ids.count(input)) { error=def.id+"：无效配方材料 "+input; return false; }
        result=std::move(parsed);
        error.clear();
        return true;
    }
    bool Inventory::load(const std::filesystem::path& path,std::string& error)
    {
        std::ifstream file(path);
        if (!file) { error="无法打开物品表："+path.string(); return false; }
        auto root=Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),error);
        return error.empty() && parseCatalog(root,defs,error);
    }
}
