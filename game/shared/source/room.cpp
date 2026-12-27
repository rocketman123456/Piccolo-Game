#include "room.h"
#include "room_construction.h"
#include <charconv>
#include "runtime/resource/asset_manager/asset_manager.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>

namespace Narusaka
{
    namespace fs = std::filesystem;
    namespace
    {
        Json loadFile(const fs::path& file)
        {
            std::ifstream stream(file);
            if (!stream) return {};
            std::string error;
            return Json::parse(std::string(std::istreambuf_iterator<char>(stream), {}), error);
        }
        Json counts(const std::map<std::string,int>& items)
        {
            Json::object result;
            for (const auto& [id,n] : items) result[id] = n;
            return result;
        }
        bool readCounts(const RoomCatalog& catalog, const Json& json, std::map<std::string,int>& out)
        {
            if (!json.is_object()) return false;
            for (const auto& [id,v] : json.object_items())
            {
                if (!catalog.furniture.count(id) || !v.is_number() || v.number_value()<0 || v.number_value()>10000 ||
                    v.number_value()!=std::floor(v.number_value())) return false;
                out[id] = v.int_value();
            }
            return true;
        }
        bool decode(const RoomCatalog& catalog,const Json& json, Layout& out)
        {
            const auto version=json["version"].number_value();
            if (version!=4 || !json["pieces"].is_array() || !readCounts(catalog,json["stock"],out.stock)) return false;
            for (const auto& row : json["pieces"].array_items())
            {
                if (!row["x"].is_number() || !row["y"].is_number() || !row["angle"].is_number()) return false;
                Piece p {row["id"].string_value(),row["type"].string_value(),row["parent"].string_value(),
                         float(row["x"].number_value()),float(row["y"].number_value()),float(row["angle"].number_value()),row["on"].bool_value()};
                p.event=row["event"].string_value();
                p.locked=row["locked"].bool_value();
                p.npc=row["npc"].bool_value();
                p.fromBag=row["fromBag"].bool_value();
                if (!row["wallHeight"].is_number() || !row["storey"].is_number() || row["storey"].number_value()!=row["storey"].int_value()) return false;
                p.wallHeight=float(row["wallHeight"].number_value());
                p.storey=row["storey"].int_value();
                if (!catalog.furniture.count(p.type) || !readCounts(catalog,row["contents"],p.contents)) return false;
                out.pieces.push_back(std::move(p));
            }
            return true;
        }
        bool same(const Piece& a, const Piece& b)
        {
            return a.id==b.id && a.type==b.type && a.parent==b.parent && a.x==b.x && a.y==b.y && a.angle==b.angle &&
                   a.on==b.on && a.contents==b.contents && a.event==b.event && a.locked==b.locked && a.npc==b.npc &&
                   a.fromBag==b.fromBag && a.wallHeight==b.wallHeight && a.storey==b.storey;
        }
    }

    bool sameLayout(const Layout& a,const Layout& b)
    {
        return a.stock==b.stock && std::equal(a.pieces.begin(),a.pieces.end(),b.pieces.begin(),b.pieces.end(),same);
    }

    static bool permitted(const RoomState& before,const RoomState& after,bool restoring)
    {
        if ((!before.room.editable && !restoring) || before.room.id!=after.room.id || before.room.editable!=after.room.editable) return false;
        auto inventory=[](const Layout& layout) {
            std::map<std::string,int64_t> total;
            for (const auto& [id,n] : layout.stock) if (n) total[id]=n;
            for (const auto& p : layout.pieces)
            {
                // The test player's furniture bag supplies instances, never warehouse or cabinet stock.
                if (!p.fromBag) ++total[p.type];
                for (const auto& [id,n] : p.contents) if (n) total[id]+=n;
            }
            return total;
        };
        if (inventory(before.layout)!=inventory(after.layout)) return false;
        for (const auto& [_,n] : after.layout.stock) if (n<0) return false;
        std::map<std::string,const Piece*> old,newer;
        for (const auto& p : before.layout.pieces) old.emplace(p.id,&p);
        for (const auto& p : after.layout.pieces)
        {
            if (!newer.emplace(p.id,&p).second) return false;
            if (!old.count(p.id) && (p.locked || !p.npc || !p.event.empty() || (!restoring && !p.contents.empty()))) return false;
        }
        const bool fixed=!before.room.editable;
        if (fixed && (before.room.custom!=after.room.custom || before.room.courses!=after.room.courses)) return false;
        if (fixed && (old.size()!=newer.size() || before.layout.stock!=after.layout.stock)) return false;
        for (const auto& [id,p] : old)
        {
            const bool protectedPiece=fixed || p->locked || !p->event.empty() || !p->npc || (!restoring && !p->contents.empty());
            if (!newer.count(id)) { if (protectedPiece) return false; continue; }
            const auto& q=*newer.at(id);
            if (q.event!=p->event || q.npc!=p->npc || q.locked!=p->locked ||
                (protectedPiece && (p->type!=q.type || p->fromBag!=q.fromBag)) ||
                ((!restoring || fixed) && p->contents!=q.contents)) return false;
            if (!fixed && !p->locked) continue;
            const Piece* node=p;
            for (size_t n=0;node;++n)
            {
                if (n>=old.size() || !newer.count(node->id)) return false;
                const auto& next=*newer.at(node->id);
                if (node->type!=next.type || node->parent!=next.parent || node->x!=next.x || node->y!=next.y ||
                    node->angle!=next.angle || node->wallHeight!=next.wallHeight || node->storey!=next.storey || node->fromBag!=next.fromBag) return false;
                if (node->parent.empty()) break;
                if (!old.count(node->parent)) return false;
                node=old.at(node->parent);
            }
        }
        return true;
    }
    bool mayEdit(const RoomState& before,const RoomState& after) { return permitted(before,after,false); }
    bool mayRestore(const RoomState& before,const RoomState& after) { return permitted(before,after,true); }

    bool RoomCatalog::load(const fs::path& assetRoot)
    {
        *this = {};
        root=assetRoot/"rooms";
        const auto data=loadFile(root/"catalog.json");
        for (const auto& entry : data["gridPalette"].array_items())
        {
            const auto& key=entry["value"].string_value();
            const auto& rgb=entry["color"].string_value();
            unsigned color=0;
            if (key.size()!=1 || rgb.size()!=6 || std::from_chars(rgb.data(),rgb.data()+6,color,16).ptr!=rgb.data()+6) return false;
            materials.emplace(key.front(),Material{entry["label"].string_value(),color});
        }
        for (const auto& f : data["furniture"].array_items())
        {
            auto number=[&](const char* key){return float(f[key].number_value());};
            Furniture def {f["id"].string_value(),f["name"].string_value(),f["model"].string_value(),f["action"].string_value(),
                           f["mount"].string_value(),number("w"),number("d"),number("h"),number("seat"),number("surface"),
                           f["solid"].bool_value(),f["stock"].int_value(),number("seatX"),number("seatY"),number("seatYaw"),
                           f["structure"].bool_value(),number("inset")};
            def.stackable=f["stackable"].bool_value();
            if (def.stackable && (def.mount!="floor" || def.surface<def.h)) return false;
            for (const auto& shape : f["colliders"].array_items())
            {
                const auto& a=shape.array_items();
                if (a.size()!=6 && a.size()!=7) return false;
                def.colliders.push_back({float(a[0].number_value()),float(a[1].number_value()),float(a[2].number_value()),
                                         float(a[3].number_value()),float(a[4].number_value()),float(a[5].number_value()),
                                         a.size()==7?float(a[6].number_value()):0.f});
            }
            if (def.id.empty() || def.w<=0 || def.d<=0 || def.h<=0 || !furniture.emplace(def.id,def).second) return false;
        }
        for (const auto& style : data["styles"].array_items())
        {
            const auto& id=style["id"].string_value();
            styles[id]=style["name"].string_value();
            for (const auto& [base,variant] : style["variants"].object_items())
            {
                if (!furniture.count(variant.string_value())) return false;
                variants[id][base]=variant.string_value();
            }
        }
        std::set<std::string> ids;
        for (const auto& r : data["rooms"].array_items())
        {
            auto number=[&](const char* key){return float(r[key].number_value());};
            Room room {r["id"].string_value(),r["building"].string_value(),r["scene"].string_value(),r["preset"].string_value(),
                       r["style"].string_value(),r["floor"].int_value(),r["stairs"].int_value(),number("x"),number("y"),number("z"),
                       number("yaw"),number("w"),number("d"),number("height"),number("door"),r["editable"].bool_value()};
            room.source=r["source"].string_value();
            room.top=r["top"].bool_value();
            room.plot=r["plot"].bool_value();
            for (const auto& m:r["modules"].array_items())
            {
                if (m.array_items().size()!=5 || m[3].number_value()<=0 || m[4].number_value()<=0) return false;
                room.modules.push_back({m[0].string_value(),float(m[1].number_value()),float(m[2].number_value()),
                                        float(m[3].number_value()),float(m[4].number_value())});
            }
            if (room.modules.empty()!=room.plot) return false;
            const auto& shell=r["shell"];
            auto length=[&](const char* key){return float(shell[key].number_value());};
            room.shell={length("wall"),length("ceiling"),length("doorWidth"),length("doorDepth"),length("doorHeight"),
                        length("stairWidth"),length("flight"),length("landing")};
            if (room.shell.wall<=0 || room.shell.ceiling<=0 || room.ceilingZ()<=0 || room.shell.doorWidth<=0 ||
                room.shell.doorDepth<=0 || room.shell.doorHeight<=0 || room.shell.stairWidth<=0 ||
                room.shell.flight<=0 || room.shell.landing<=0) return false;
            if (room.id.empty() || room.id.find_first_of("/\\")!=std::string::npos || !ids.insert(room.id).second ||
                room.w<6 || room.w>8 || room.d<(room.plot?10:11) || room.d>12.25f || std::fmod(room.w,2*cellSize) ||
                std::fmod(room.d,cellSize) || std::fmod(room.door,cellSize) || (room.plot ? room.height!=12*cellSize || room.shell.ceiling!=cellSize : room.height!=3 && room.height!=3.25f)) return false;
            if (!r["courses"].is_null())
            {
                if (room.plot || !RoomGrid(room).compile(*this,room,r["courses"].string_value())) return false;
                room.custom=false; // The scene already contains the authored mesh and colliders.
            }
            const auto file=root/"layouts"/(room.id+".json");
            if (fs::exists(file))
            {
                const auto meta=loadFile(file);
                if (meta["editable"].is_bool()) room.editable=meta["editable"].bool_value();
                if (meta["preset"].is_string()) room.preset=meta["preset"].string_value();
                if (styles.count(meta["style"].string_value())) room.style=meta["style"].string_value();
            }
            rooms.push_back(std::move(room));
        }
        presets={{"home","日常住宅"},{"bedroom","卧室"},{"washitsu","和室"},{"study","书房"},{"cafe","喫茶店"},
                 {"diner","吧台餐馆"},{"bar","居酒屋"},{"market","杂货店"},{"books","书店"},{"studio","摄影棚"},
                 {"store","便利店"},{"fish","鲜鱼摊"},{"fruit","水果摊"},{"food","熟食摊"},{"stall","杂物摊"},
                 {"harbor","渔家住宅"},{"warehouse","仓库"},{"workshop","修理工坊"},{"hotel","旅馆客房"},{"office","办公室"},
                 {"empty","空房间"}};
        std::error_code ec;
        for (const auto& file : fs::directory_iterator(root/"templates",ec))
        {
            if (file.path().extension()!=".json") continue;
            Layout layout;
            const auto document=loadFile(file.path());
            if (!decode(*this,document,layout)) continue;
            const auto name=file.path().stem().string();
            for (const auto& room : rooms)
                if (room.id==document["room"].string_value()) { templateRooms["user."+name]=room; break; }
            templates.emplace("user."+name,std::move(layout));
            presets["user."+name]="自定 · "+name;
        }
        return !rooms.empty() && !furniture.empty() && !styles.empty();
    }

    Layout RoomCatalog::layout(const Room& room) const
    {
        RoomState state {room,{}};
        const auto file=root/"layouts"/(room.id+".json");
        if (fs::exists(file) && read(file,state)) return std::move(state.layout);
        state.layout=generate(room,room.preset,room.style);
        if (room.plot) fillFloor(*this,state,0);
        return std::move(state.layout);
    }

    bool RoomCatalog::read(const fs::path& file, RoomState& state) const
    {
        auto data=loadFile(file);
        Layout next;
        if (data["room"].string_value()!=state.room.id || !decode(*this,data,next)) return false;
        if (!data["courses"].is_null())
        {
            Room room=state.room;
            if (room.plot || !room.editable || data["width"].number_value()!=room.w || data["depth"].number_value()!=room.d ||
                !RoomGrid(room).compile(*this,room,data["courses"].string_value()) || !validate(room,next).empty()) return false;
            state.room=std::move(room);
        }
        else if (!validate(state.room,next).empty()) return false;
        const auto& preset=data["preset"].string_value();
        const auto& style=data["style"].string_value();
        if (presets.count(preset)) state.room.preset=preset;
        if (styles.count(style)) state.room.style=style;
        state.layout=std::move(next);
        return true;
    }

    bool RoomCatalog::save(const fs::path& file, const RoomState& state) const
    {
        if (!validate(state.room,state.layout).empty()) return false;
        Json::array rows;
        for (const auto& p : state.layout.pieces)
            rows.emplace_back(Json::object{{"id",p.id},{"type",p.type},{"parent",p.parent},{"x",p.x},{"y",p.y},
                {"angle",p.angle},{"on",p.on},{"event",p.event},{"locked",p.locked},{"npc",p.npc},{"contents",counts(p.contents)},
                {"fromBag",p.fromBag},{"wallHeight",p.wallHeight},{"storey",p.storey}});
        Json::object fields{{"version",4},{"room",state.room.id},{"editable",state.room.editable},{"pieces",std::move(rows)},
                               {"preset",state.room.preset},{"style",state.room.style},{"stock",counts(state.layout.stock)}};
        if (state.room.custom)
        {
            fields["courses"]=state.room.courses;
            fields["width"]=state.room.w;
            fields["depth"]=state.room.d;
        }
        Json data(std::move(fields));
        std::error_code ec;
        fs::create_directories(file.parent_path(),ec);
        return !ec && Piccolo::AssetManager::writeJson(file,data.dump());
    }
}
