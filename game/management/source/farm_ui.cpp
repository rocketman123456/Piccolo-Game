#include "farm.h"
#include "item_catalog.h"
#include "runtime/core/base/macro.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <imgui.h>
#include <algorithm>

namespace Narusaka
{
    using namespace Piccolo;

    void drawItemIcon(GameCanvas& canvas, UIRect rect, const std::string& icon)
    {
            const auto item=Item(std::find(std::begin(icons),std::end(icons),icon)-std::begin(icons));
            const auto origin = rect.pos + rect.size * .5f;
            const float scale = std::min(rect.size.x, rect.size.y) / 44.f;
            const auto at = [&](float x, float y) { return origin + Vector2(x,y) * scale; };
            const auto fill = [&](float x,float y,float w,float h,UIColor color,float radius) {
                canvas.fill(at(x,y),at(x+w,y+h),color,radius*scale);
            };
            const auto dot = [&](float x,float y,float radius,UIColor color) {
                canvas.circle(at(x,y),radius*scale,color);
            };
            constexpr auto paper=rgba(255,240,203), mint=rgba(151,219,184),
                           timber=rgba(215,149,91), steel=rgba(181,210,213), orange=rgba(248,133,67);
            if (item <= Pick)
            {
                fill(-2,-10,5,27,timber,2);
                if (item == Axe) canvas.quad(at(-5,-12),at(11,-16),at(14,0),at(-5,-3),steel);
                else if (item == Hoe) fill(-12,-13,24,10,steel,2);
                else canvas.triangle(at(-17,-5),at(0,-16),at(17,-5),steel);
            }
            else if (item == Can)
            {
                canvas.circle(at(10,0),8*scale,steel,3*scale);
                canvas.triangle(at(-19,-9),at(0,2),at(-7,11),steel);
                fill(-11,-6,22,19,rgba(84,185,194),3);
                fill(-12,-7,24,4,steel,2);
            }
            else if (item == Wood)
            {
                fill(-14,-8,27,17,timber,6);
                dot(-10,0,8,paper);
                dot(-10,0,4,timber);
            }
            else if (item == Stone) canvas.quad(at(-15,9),at(-8,-9),at(7,-13),at(16,9),steel);
            else if (item == Apron)
            {
                canvas.circle(at(0,-10),6*scale,paper,2*scale);
                canvas.quad(at(-7,-9),at(7,-9),at(15,15),at(-15,15),mint);
                fill(-6,2,12,8,paper,2);
            }
            else if (item == Soup)
            {
                dot(0,2,13,paper);
                fill(-16,-12,32,14,rgba(58,76,76),1);
                fill(-15,-3,30,6,orange,3);
                for (int i:{-6,0,6}) fill(i,-15,2,8,mint,1);
            }
            else
            {
                if (item <= CarrotSeed || (item>=TomatoSeed && item<=PumpkinSeed)) fill(-13,-15,26,31,timber,3);
                if (item == Turnip || item == TurnipSeed) dot(0,3,9,paper);
                else if (item==Tomato || item==TomatoSeed) dot(0,4,10,rgba(236,73,46));
                else if (item==Corn || item==CornSeed) fill(-6,-6,12,20,rgba(255,201,63),6);
                else if (item==Cabbage || item==CabbageSeed) { dot(0,4,11,rgba(76,158,81)); dot(2,2,8,mint); }
                else if (item==Pumpkin || item==PumpkinSeed) { for (int x:{-6,6,0}) dot(x,4,7,x?orange:rgba(255,178,52)); }
                else canvas.triangle(at(-9,-4),at(9,-4),at(-3,14),orange);
                dot(-4,-8,5,mint);
                dot(4,-9,5,rgba(157,201,76));
            }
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
        const float scale=std::min({1.f,w/712.f,h/(storage?640.f:520.f)});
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
        ui.set("notice",notice);
        rows(slotRows,"slots",page*24,bag?24:8);
        if (!bag)
        {
            drawTarget(x,y,w,h);
            ui.set("hint",interactionHint.empty()?hint:interactionHint);
            ui.draw({x,y},{w,h},false,scale);
            return;
        }
        ui.set("backpackOpen",!selling && !storage);
        ui.set("saleOpen",selling);
        ui.set("storage",storage);
        ui.set("panelOffset",0);
        ui.set("panelHeight",storage?624:480);
        ui.set("gridY",storage?344:selling?208:144);
        ui.set("title",selling?"神社售卖箱":storage?"储物箱":"随身背包");
        ui.set("filterName",filter?categoryNames[filter-1]:"全部分类");
        ui.set("page",std::string("背包  ")+std::to_string(page+1)+" / "+std::to_string(inv.capacity/24)+(inv.capacity>24?"  P 翻页":""));
        ui.set("actions",std::string("S 整理   L 快捷栏")+(inv.locked?"已锁":"可整理")+"   C 储物   T 维修   "+(inv.capacity==24?"U 扩容 100 元":"已扩容 48 格"));
        ui.set("craft",std::string("G 围裙 · ")+(inv.equipped.item==Empty?"未装备":"已装备")+"    F 煮汤    X 饮用    料理剩余 "+std::to_string(energy)+" 次");
        if (storage) rows(chestRows,"chest",48,24);
        ui.set("sellActive",selling && inv.total()>0);
        if (selling)
        {
            rows(trayRows,"tray",72,4);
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
        ui.set("detail",detail.empty()?(selling?"点击预留格调整数量，拖回撤销，关闭不扣货":storage?"Shift + 左键快速存取，C 收起储物箱":"悬停查看详情  ·  数字键移至快捷栏"):detail);
        const bool ghost=dragging>=0 && ImGui::IsMouseDown(dragButton);
        ui.set("showGhost",ghost);
        if (ghost)
        {
            ui.set("ghostX",(mouse.x-x)/scale-22.f);
            ui.set("ghostY",(mouse.y-y)/scale-22.f);
        }
        ui.draw({x,y},{w,h},true,scale);
        if (!bag) return;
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
