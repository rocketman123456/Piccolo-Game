#include "farm.h"
#include "item_catalog.h"
#include "runtime/function/story/story.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace Narusaka
{
    namespace
    {
        bool integer(const Json& value,int low,int high)
        {
            const auto n=value.number_value();
            return value.is_number() && n>=low && n<=high && n==std::floor(n);
        }
    }

    Json Inventory::snapshot() const
    {
        auto encode=[&](Stack s)->Json {
            if (s.item==Empty) return {};
            return Json::object{{"id",defs[s.item].id},{"quantity",s.quantity},{"quality",s.quality},{"durability",s.durability}};
        };
        auto rows=[&](const auto& stacks,int length) {
            Json::array result;
            result.reserve(length);
            for (int i=0;i<length;++i) result.push_back(encode(stacks[i]));
            return result;
        };
        return Json::object{{"capacity",capacity},{"selected",selected},{"locked",locked},
            {"slots",rows(slots,capacity)},{"chest",rows(chest,page)},{"equipped",encode(equipped)}};
    }

    bool Inventory::restore(const Json& data)
    {
        if (!integer(data["capacity"],page,maximum) || data["capacity"].int_value()%page ||
            !integer(data["selected"],0,belt-1) || !data["locked"].is_bool() || !data.object_items().count("equipped")) return false;
        auto decode=[&](const Json& entry,Stack& stack) {
            if (entry.is_null()) return true;
            auto it=std::find_if(defs.begin(),defs.end(),[&](const ItemDef& d){return d.id==entry["id"].string_value();});
            if (it==defs.end() || !integer(entry["quantity"],1,it->limit) || !integer(entry["quality"],0,2) ||
                !integer(entry["durability"],0,it->durability)) return false;
            stack={Item(it-defs.begin()),entry["quantity"].int_value(),entry["quality"].int_value(),entry["durability"].int_value()};
            return true;
        };
        const int size=data["capacity"].int_value();
        decltype(slots) pack{};
        decltype(chest) stored{};
        Stack worn;
        if (data["slots"].array_items().size()!=size_t(size) || data["chest"].array_items().size()!=page ||
            !decode(data["equipped"],worn) || (worn.item!=Empty && worn.item!=Apron)) return false;
        for (int i=0;i<size;++i) if (!decode(data["slots"][i],pack[i])) return false;
        for (int i=0;i<page;++i) if (!decode(data["chest"][i],stored[i])) return false;
        slots=pack;
        chest=stored;
        equipped=worn;
        capacity=size;
        selected=data["selected"].int_value();
        locked=data["locked"].bool_value();
        tray={};
        return true;
    }

    bool Farm::save() const
    {
        if (saveFile.empty()) return true;
        Json::array fields;
        for (const auto& [cell,p]:plots)
        {
            if (!p.cleared && !p.tilled) continue;
            fields.emplace_back(Json::object{{"x",cell.first},{"y",cell.second},{"cleared",p.cleared},{"tilled",p.tilled},
                {"crop",p.crop==Empty ? "" : inv.defs[p.crop].id},{"wet",p.wet},{"growth",p.growth},
                {"elapsed",p.elapsed},{"quality",p.quality}});
        }
        Json::object overflow;
        for (int i=0;i<int(inv.defs.size());++i)
        {
            const auto& id=inv.defs[i].id;
            auto it=state->items().find(id);
            const int surplus=(it==state->items().end()?0:it->second.int_value())-inv.count(Item(i));
            if (surplus<0) return false;
            if (surplus) overflow[id]=surplus;
        }
        const Json root=Json::object{{"version",1},{"story",state->snapshot()},{"inventory",inv.snapshot()},
            {"energy",energy},{"plots",pendingPlots.is_null()?Json(std::move(fields)):pendingPlots},{"overflow",std::move(overflow)}};
        auto bytes=root.dump();
        std::error_code ec;
        std::filesystem::create_directories(saveFile.parent_path(),ec);
        if (ec) return false;
        // Only a previously validated or successfully written snapshot may replace the backup.
        if (!lastSave.empty() && !Piccolo::AssetManager::writeJson(saveFile.string()+".bak",lastSave)) return false;
        if (!Piccolo::AssetManager::writeJson(saveFile,bytes)) return false;
        lastSave=std::move(bytes);
        return true;
    }

    bool Farm::restorePlots(const Json& fields)
    {
        if (!fields.is_array() || fields.array_items().size()>240) return false;
        std::map<Cell,Plot> changes;
        for (const auto& row:fields.array_items())
        {
            if (!integer(row["x"],-22,22) || !integer(row["y"],-19,3) || !row["cleared"].is_bool() ||
                !row["tilled"].is_bool() || !row["wet"].is_bool() || !row["crop"].is_string() ||
                !integer(row["growth"],0,2) || !integer(row["quality"],0,2) || !row["elapsed"].is_number()) return false;
            Cell cell{row["x"].int_value(),row["y"].int_value()};
            if (std::abs(cell.first)<4 || cell.first%2 || cell.second%2==0) return false;
            auto [it,inserted]=changes.try_emplace(cell);
            if (!inserted) return false;
            auto& p=it->second;
            p.cleared=row["cleared"].bool_value();
            p.tilled=row["tilled"].bool_value();
            p.wet=row["wet"].bool_value();
            p.growth=row["growth"].int_value();
            p.quality=row["quality"].int_value();
            p.elapsed=float(row["elapsed"].number_value());
            const auto& crop=row["crop"].string_value();
            if (!crop.empty())
            {
                p.species=cropFor(crop);
                if (!p.species) return false;
                p.crop=p.species->produce;
            }
            if ((!p.tilled && (!p.cleared || p.wet || p.crop!=Empty)) || (p.growth==2 && p.wet) ||
                (p.crop==Empty && (p.quality || p.growth || p.elapsed)) || (!p.wet && p.elapsed) ||
                (p.species && !(p.elapsed>=0 && p.elapsed<p.duration()))) return false;
            if (!plots.empty())
            {
                auto base=plots.find(cell);
                if (base==plots.end() || p.cleared!=(base->second.obstacle!=Empty)) return false;
                p.object=base->second.object;
            }
        }
        if (plots.empty()) { pendingPlots=fields; return true; }
        growing.clear();
        for (const auto& [cell,plot]:changes)
        {
            auto& p=plots.at(cell);
            p=plot;
            if (p.wet && p.crop!=Empty) growing.push_back(&p);
            p.refresh();
        }
        return true;
    }

    void Farm::restore()
    {
        bool damaged=false;
        for (bool backup:{false,true})
        {
            const auto path=saveFile.string()+(backup?".bak":"");
            std::ifstream file(path,std::ios::binary|std::ios::ate);
            if (!file) continue;
            damaged=true;
            const auto size=file.tellg();
            if (size<=0 || size>16*1024*1024) continue;
            std::string bytes(size_t(size),'\0');
            if (!file.seekg(0).read(bytes.data(),size)) continue;
            std::string error;
            auto root=Json::parse(bytes,error);
            if (!error.empty() || root["version"]!=Json(1) || !integer(root["energy"],0,3) || !root["overflow"].is_object()) continue;
            auto staged=*state;
            Inventory restored;
            restored.defs=inv.defs;
            if (!staged.restore(root["story"],error) || !restored.restore(root["inventory"])) continue;
            bool consistent=true;
            for (int i=0;i<int(inv.defs.size());++i)
            {
                const auto& id=inv.defs[i].id;
                auto it=staged.items().find(id);
                const int excess=(it==staged.items().end()?0:it->second.int_value())-restored.count(Item(i));
                const auto& pending=root["overflow"][id];
                if (excess<0 || (excess ? pending!=Json(excess) : !pending.is_null())) { consistent=false; break; }
            }
            if (!consistent || !restorePlots(root["plots"])) continue;
            *state=std::move(staged);
            inv=std::move(restored);
            energy=root["energy"].int_value();
            if (bytes.back()=='\n') bytes.pop_back();
            lastSave=std::move(bytes);
            sync();
            if (backup) message("主存档不可用，已从备份恢复");
            return;
        }
        if (damaged) message("存档损坏，已使用初始背包");
    }
}
