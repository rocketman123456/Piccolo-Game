#include "farm.h"
#include "game_controls.h"
#include "item_catalog.h"
#include "icon_atlas.h"
#include "runtime/core/base/macro.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <imgui.h>
#include <algorithm>

namespace Narusaka
{
    using namespace Piccolo;

    void drawItemIcon(GameCanvas& canvas, UIRect rect, const std::string& icon)
    {
        static const IconAtlas atlas(g_runtime_global_context.m_asset_manager->getFullPath("asset/item-icons.json"));
        if (!atlas.contains(icon)) {LOG_ERROR("缺少物品缩略图 {}",icon);return;}
        const float width=std::min(rect.size.x,rect.size.y);
        atlas.draw(canvas,icon,rect.pos+(rect.size-Vector2(width))*.5f,width);
    }

    static std::string rowId(const char* list,int i) { return std::string(list)+'.'+std::to_string(i); }

    void Farm::loadUI()
    {
        if (!ui.load(g_runtime_global_context.m_asset_manager->getFullPath("asset/ui/farm.ui.json"))) LOG_ERROR("{}",ui.error());
        ui.on("close",[this](int){close();});
        ui.on("sell",[this](int){sell();});
        ui.on("filter",[this](int){filter=(filter+1)%7;});
        ui.on("plus",[this](int){inv.reserve(tradeRow,inv.tray[tradeRow].quantity+1);});
        ui.on("minus",[this](int){inv.reserve(tradeRow,inv.tray[tradeRow].quantity-1);});
        ui.on("menuChoose",[this](int index){
            if (!listOpen) return;
            const auto& rows=menuRows;
            if (index<0 || index>=int(rows.size())) return;
            runListRow(rows[size_t(index)].act);
        });
        auto bindIcons=[&](const char* list,int first,int length,bool paged=false) {
            for (int i=0;i<length;++i)
                ui.custom(rowId(list,i)+".icon",[this,list,first,i,paged](GameCanvas& canvas,UIRect rect) {
                    const int index=first+i+(paged?page*24:0);
                    const auto s=inv.display(index);
                    const auto r=ui.rect(rowId(list,i));
                    const float k=rect.size.y/44;
                    auto badge=[&](float x,float y,std::string text,UIColor color) {
                        auto size=canvas.measure(text,0,14*k);
                        canvas.text(r.pos+Vector2(x,y)*k-size*.5f,color,text,0,14*k);
                    };
                    constexpr auto gold=rgba(255,199,94);
                    if (index<8) badge(12,14,std::to_string(index+1),index==inv.selected?gold:rgba(177,193,182));
                    if (s.item==Empty) return;
                    const auto& def=inv.defs[s.item];
                    drawItemIcon(canvas,rect,def.icon);
                    if (def.limit>1) badge(61,14,std::to_string(s.quantity),gold);
                    if (s.quality) badge(61,36,s.quality==1?"优":"特",gold);
                    if (def.durability)
                    {
                        auto p=r.pos+Vector2(11,46)*k;
                        canvas.fill(p,p+Vector2(52,3)*k,rgba(121,62,47));
                        canvas.fill(p,p+Vector2(52.f*s.durability/def.durability,3)*k,rgba(151,219,184));
                    }
                    if (filter && def.category!=categories[filter-1]) canvas.fill(r.pos,r.pos+r.size,rgba(20,32,36,198),6*k);
                });
        };
        bindIcons("belt",0,8);
        bindIcons("backpack",0,24,true);
        bindIcons("chest",48,24);
        bindIcons("tray",72,4);
        ui.custom("ghost.icon",[this](GameCanvas& c,UIRect r) {
            auto s=inv.display(dragging);
            if (s.item!=Empty) drawItemIcon(c,r,inv.defs[s.item].icon);
        });
    }

    void Farm::draw(float x,float y,float w,float h)
    {
        if (w<=0 || h<=0) return;
        const float scale=Controls::inventoryScale(w,h)*Controls::inventoryZoom;
        const auto cursor=ImGui::GetMousePos();
        const Vector2 mouse(cursor.x,cursor.y);
        auto rect=[&](int i) {
            return i>=72?ui.rect(rowId("tray",i-72)):i>=48?ui.rect(rowId("chest",i-48)):ui.rect(rowId("backpack",i%24));
        };
        auto rows=[&](RowCache& cache,const char* key,int first,int length) {
            const int selected=inv.selected-first;
            const int hover=bag ? hovered-first : -1;
            const int trade=selling && first==72 ? tradeRow : -1;
            auto local=[length](int i){ return i>=0 && i<length ? i : -1; };
            bool changed=cache.first!=first || cache.length!=length || cache.selected!=local(selected) ||
                         cache.hover!=local(hover) || cache.trade!=trade;
            for (int i=0;i<length;++i)
            {
                const auto item=inv.display(first+i).item;
                changed |= cache.items[i]!=item;
                cache.items[i]=item;
            }
            if (!changed) return;
            cache.first=first; cache.length=length; cache.selected=local(selected); cache.hover=local(hover); cache.trade=trade;
            Json::array entries;
            entries.reserve(length);
            for (int i=first;i<first+length;++i)
            {
                const auto item=cache.items[i-first];
                bool active=i==inv.selected || (selling && i==72+tradeRow);
                entries.emplace_back(Json::object{{"text",item==Empty?"":label(item)},{"selected",active},
                    {"background",active?Json::array{105,77,38}:bag && i==hovered?Json::array{39,98,83}:Json::array{58,76,76}}});
            }
            ui.set(key,std::move(entries));
        };
        ui.set("hud",!bag);
        ui.set("bagOpen",bag);
        if (displayedMoney!=money() || displayedBag!=bag)
        {
            displayedMoney=money(); displayedBag=bag;
            ui.set("wallet",(bag?"余额  ":"")+std::to_string(displayedMoney)+" 元");
        }
        ui.set("hasNotice",!notice.empty());
        ui.set("notice",Controls::hints(notice));
        if (bag && Controls::usingPad() && hovered<0) hovered=page*Inventory::page;
        rows(slotRows,"slots",page*24,bag?24:8);
        if (!bag)
        {
            drawTarget(x,y,w,h);
            ui.set("bagLabel",Text::get("farm.bag"));
            ui.set("hint",interactionHint.empty()?Controls::hints(hint):interactionHint);
            ui.draw({x,y},{w,h},false,scale);
            return;
        }
        ui.set("inventoryVisible",!listOpen);
        ui.set("backpackOpen",!selling && !storage);
        ui.set("saleOpen",selling);
        ui.set("storage",storage);
        ui.set("panelOffset",0);
        ui.set("panelHeight",storage?624:480);
        ui.set("gridY",storage?344:selling?208:144);
        ui.set("title",Text::get(selling?"farm.sale":storage?"farm.chest":"farm.title"));
        ui.set("filterName",filter?categoryNames[filter-1]:"全部分类");
        ui.set("closeLabel",Text::get("farm.close"));
        ui.set("page",std::string("背包  ")+std::to_string(page+1)+" / "+std::to_string(inv.capacity/24));
        if (storage)
        {
            ui.set("storageKeys",Text::get("farm.storage"));
            rows(chestRows,"chest",48,24);
        }
        else if (!selling)
        {
            ui.set("actions",Text::get("farm.actions",{{"state",Text::lookup(inv.locked?"farm.locked":"farm.unlocked")},
                {"upgrade",Text::get(inv.capacity==24?"farm.upgrade":"farm.expanded")}}));
            ui.set("craft",Text::get("farm.craft",{{"apron",Text::lookup(inv.equipped.item==Empty?"farm.off":"farm.on")},
                {"count",std::to_string(energy)}}));
        }
        const bool menuWasOpen=listOpen;
        ui.set("menuOpen",listOpen);
        if (listOpen)
        {
            const auto& menu=menuRows;
            if (listRow>=int(menu.size())) listRow=0;
            ui.set("menuTitle",selling?"售卖操作":storage?"储物操作":"背包操作");
            ui.set("menuHelp",Controls::hints("[vertical] 选择   [confirm] 确认   [cancel] 关闭"));
            Json::array entries;
            entries.reserve(menu.size());
            for (size_t i=0;i<menu.size();++i)
            {
                const bool active=int(i)==listRow;
                entries.emplace_back(Json::object{{"text",menu[i].label},
                    {"background",active?Json::array{39,98,83}:Json::array{58,76,76}}});
            }
            ui.set("menuRows",std::move(entries));
            ui.set("menuHeight",88+34*int(menu.size()));
        }
        ui.set("sellActive",selling && inv.total()>0);
        if (selling)
        {
            rows(trayRows,"tray",72,4);
            ui.set("sellLabel",Text::get("farm.sell"));
            ui.set("total","合计  "+std::to_string(inv.total())+" 元");
            ui.set("quantity","预留  "+std::to_string(inv.tray[tradeRow].quantity));
        }
        std::string detail;
        const auto s=inv.display(hovered);
        if (s.item!=Empty)
        {
            const auto& d=inv.defs[s.item];
            const auto category=std::find(std::begin(categories),std::end(categories),d.category)-std::begin(categories);
            detail=d.name+" · "+categoryNames[category]+" ×"+std::to_string(s.quantity)+"/"+std::to_string(d.limit)+(s.quality==2?"  特级":s.quality?"  优质":"  普通");
            detail+=d.durability?"  耐久 "+std::to_string(s.durability)+"/"+std::to_string(d.durability):d.price?"  单价 "+std::to_string(inv.price(s))+" 元":"  不可售";
            if (!selling && !storage) ui.set("description",d.description);
        }
        else ui.set("description","左拖移动   右拖单个   Shift + 右拖半组   Shift + 左键快移   双击归集");
        if (Controls::usingPad() && !storage && !selling)
            ui.set("description",Text::get("farm.select"));
        if (selling && Controls::usingPad()) detail=Text::get("farm.trade");
        ui.set("detail",detail.empty()?(selling?"点击预留格调整数量，拖回撤销，关闭不扣货":storage?Controls::hints("{E} 快速存取"):"选择物品查看详情"):detail);
        const bool ghost=dragging>=0 && ImGui::IsMouseDown(dragButton);
        ui.set("showGhost",ghost);
        if (ghost)
        {
            ui.set("ghostX",(mouse.x-x)/scale-22.f);
            ui.set("ghostY",(mouse.y-y)/scale-22.f);
        }
        ui.draw({x,y},{w,h},true,scale);
        if (!bag || menuWasOpen || (Controls::usingPad() && dragging<0)) return;
        hovered=-1;
        for (int i=0;i<24+(storage?24:selling?4:0);++i)
        {
            int index=i<24?page*24+i:(storage?48:72)+i-24;
            if (!rect(index).contains(mouse)) continue;
            auto item=inv.display(index).item;
            if (!filter || item==Empty || inv.defs[item].category==categories[filter-1]) hovered=index;
            break;
        }
        if (dragging>=0 && !ImGui::IsMouseDown(dragButton))
        {
            if (hovered>=0 && ImGui::IsMouseReleased(dragButton)) move(dragging,hovered,dragQuantity);
            dragging=-1;
        }
        auto stack=inv.display(hovered);
        if (dragging>=0 || stack.item==Empty || (!ImGui::IsMouseClicked(0) && !ImGui::IsMouseClicked(1))) return;
        if (hovered>=72) tradeRow=hovered-72;
        dragButton=ImGui::IsMouseClicked(1)?1:0;
        if (!dragButton && ImGui::GetIO().KeyShift) return quick(hovered);
        if (!dragButton && !selling && ImGui::IsMouseDoubleClicked(0)) { inv.gather(hovered); sync(); }
        dragQuantity=dragButton?(ImGui::GetIO().KeyShift?(stack.quantity+1)/2:1):0;
        dragging=hovered;
    }
}
