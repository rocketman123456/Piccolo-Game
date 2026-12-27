#include "farm.h"
#include "runtime/function/story/story.h"
#include <GLFW/glfw3.h>
#include <algorithm>

namespace Narusaka
{
    namespace
    {
        int findSlot(const Inventory& inv,Item item)
        {
            for (int i=0;i<inv.capacity;++i)
                if (inv.slots[i].item==item) return i;
            return -1;
        }
    }

    void Farm::sync()
    {
        // Story owns backpack totals. Keep the player's layout and metadata across map changes.
        const auto& items=state->items();
        for (int i=0;i<int(inv.defs.size());++i)
        {
            const auto& def=inv.defs[i];
            const auto it=items.find(def.id);
            int delta=(it==items.end() ? 0 : it->second.int_value())-inv.count(Item(i));
            if (delta>=0) continue;
            inv.tray={};
            for (int n=inv.capacity-1;n>=0 && delta<0;--n)
                if (inv.slots[n].item==i)
                {
                    const int amount=std::min(-delta,inv.slots[n].quantity);
                    inv.remove(n,amount);
                    delta+=amount;
                }
        }
        for (int i=0;i<int(inv.defs.size());++i)
        {
            const auto& def=inv.defs[i];
            const auto it=items.find(def.id);
            if (it==items.end()) continue;
            int delta=it->second.int_value()-inv.count(Item(i));
            if (delta<=0) continue;
            int room=0;
            for (int n=0;n<inv.capacity;++n)
            {
                const auto& slot=inv.slots[n];
                if (slot.item==Empty) room+=def.limit;
                else if (slot.item==i && !slot.quality && slot.durability==def.durability)
                    room+=def.limit-slot.quantity;
            }
            const int amount=std::min(room,delta);
            if (amount && inv.add({Item(i),amount,0,def.durability})) delta-=amount;
            if (delta) message("背包已满 · 腾出空间后领取剧情物品");
        }
        revision=state->revision();
    }

    bool Farm::change(Item item,int delta,int quality)
    {
        const auto& def=inv.defs[item];
        if (delta<0)
        {
            const int index=inv.selected;
            if (inv.slots[index].item!=item || inv.slots[index].quantity<-delta ||
                !state->exchange({{def.id,delta}})) return false;
            inv.remove(index,-delta);
            inv.refillBelt(index,item);
            return true;
        }
        const auto before=inv.slots;
        if (!inv.add({item,delta,quality,def.durability})) return false;
        if (state->exchange({{def.id,delta}})) return true;
        inv.slots=before;
        return false;
    }

    void Farm::scroll(double delta)
    {
        if (busy() || !delta) return;
        inv.selected=(inv.selected+(delta>0 ? -1 : 1)+Inventory::belt)%Inventory::belt;
    }

    void Farm::move(int from,int to,int quantity)
    {
        if (from==to)
        {
            if (from>=0 && from<Inventory::belt) inv.selected=from;
            return;
        }
        transfer(from,to,quantity);
    }

    void Farm::quick(int index) { transfer(index,-1,0); }

    void Farm::transfer(int from,int to,int quantity)
    {
        if (!inv.transfer(from,to,quantity,storage,selling,*state)) return message(selling ? "请检查售价、数量和预留格" : "无法转移，物品已保留");
        if (!selling) sync();
        else if (to>=Inventory::sale) tradeRow=to-Inventory::sale;
        else if (to<0) for (int i=0;i<int(inv.tray.size());++i) if (inv.tray[i].slot==from) tradeRow=i;
    }

    void Farm::sell()
    {
        const int amount=inv.total();
        if (!selling || !amount) return;
        if (!inv.sell(*state)) return message("无法结算，物品已保留");
        dragging=-1;
        message("已售出  +"+std::to_string(amount)+" 元");
    }

    bool Farm::craft(Item output)
    {
        if (!inv.craft(output,*state)) { message("制作失败 · 请检查材料和背包空间"); return false; }
        message("制成了"+inv.defs[output].name);
        return true;
    }

    void Farm::eat(int index)
    {
        if (index<0 || index>=inv.capacity || inv.slots[index].item!=Soup) return message("请选择蔬菜汤");
        if (energy) return message("料理效果剩余 "+std::to_string(energy)+" 次播种");
        if (!state->exchange({{inv.defs[Soup].id,-1}})) return message("当前无法进食");
        inv.remove(index,1);
        energy=3;
        message("喝下蔬菜汤 · 下三次播种品质提升");
    }

    void Farm::openActions()
    {
        listOpen=true;
        listRow=0;
        menuRows.clear();
        const auto add=[&](Act act,const char* label) { menuRows.push_back({act,label}); };
        if (selling)
        {
            if (inv.total()>0) add(Act::Sell,"出售");
            const auto& row=inv.tray[tradeRow];
            if (row.slot>=0 && row.quantity<inv.slots[row.slot].quantity) add(Act::TradeUp,"预留 +1");
            if (row.quantity) add(Act::TradeDown,"预留 −1");
            add(Act::Chest,"收起售卖箱");
        }
        else if (storage)
        {
            add(Act::Sort,"整理");
            add(Act::Chest,"收起储物箱");
        }
        else
        {
            add(Act::Sort,"整理");
            add(Act::Lock,inv.locked?"整理含快捷栏":"锁定快捷栏");
            add(Act::Chest,"打开储物箱");
            add(Act::Repair,"维修工具");
            if (inv.capacity<Inventory::maximum) add(Act::Expand,"扩容 100 元");
            if (inv.capacity>Inventory::page) add(Act::Page,"翻页");
            add(Act::Filter,"筛选分类");
            if (!energy && findSlot(inv,Soup)>=0) add(Act::Drink,"饮用蔬菜汤");
            add(Act::Soup,"煮蔬菜汤");
            if (inv.equipped.item!=Empty) add(Act::Apron,"卸下围裙");
            else add(Act::Apron,findSlot(inv,Apron)>=0?"穿上围裙":"制作围裙");
            if (hovered>=0 && inv.display(hovered).item!=Empty) add(Act::Quick,"快速转移");
        }
    }

    void Farm::runListRow(Act act)
    {
        listOpen=false;
        if (act==Act::Sort)
        {
            inv.sort();
            message(inv.locked ? "已整理 · 快捷栏保持不变" : "已整理全部物品");
            sync();
        }
        else if (act==Act::Lock)
        {
            inv.locked=!inv.locked;
            message(inv.locked ? "快捷栏已锁定" : "整理时将包含快捷栏");
        }
        else if (act==Act::Chest)
        {
            if (selling) { close(); return; }
            storage=!storage;
            hovered=page*Inventory::page;
            filter=0;
        }
        else if (act==Act::Repair)
        {
            for (auto& slot:inv.slots)
                if (slot.item!=Empty) slot.durability=inv.defs[slot.item].durability;
            message("随身工具已修复");
        }
        else if (act==Act::Expand)
        {
            if (inv.capacity==Inventory::maximum) return message("背包已达最大容量");
            if (!state->exchange({},-100)) return message("扩容需要 100 元");
            inv.capacity=Inventory::maximum;
            message("背包已扩至 48 格");
        }
        else if (act==Act::Page)
        { page=1-page; hovered=page*Inventory::page; }
        else if (act==Act::Filter)
            filter=(filter+1)%7;
        else if (act==Act::Drink)
            eat(hovered>=0 && inv.display(hovered).item==Soup ? hovered : findSlot(inv,Soup));
        else if (act==Act::Soup)
            craft(Soup);
        else if (act==Act::Apron)
        {
            if (inv.equipped.item!=Empty)
            {
                const auto slots=inv.slots;
                if (!inv.add(inv.equipped)) return message("请为围裙腾出一格");
                if (!state->exchange({{inv.defs[Apron].id,1}})) { inv.slots=slots; return message("无法卸下围裙"); }
                inv.equipped={};
                message("已卸下围裙");
            }
            else if (int index=findSlot(inv,Apron);index>=0)
            {
                if (!state->exchange({{inv.defs[Apron].id,-1}})) return message("无法装备围裙");
                inv.equipped=inv.slots[index];
                inv.remove(index,1);
                message("已穿上围裙 · 播种品质提升");
            }
            else if (craft(Apron)) message("制成围裙 · 在背包操作中选择穿上");
        }
        else if (act==Act::Quick)
        {
            if (hovered>=0 && inv.display(hovered).item!=Empty) quick(hovered);
        }
        else if (act==Act::Sell)
            sell();
        else if (act==Act::TradeUp)
            inv.reserve(tradeRow,inv.tray[tradeRow].quantity+1);
        else if (act==Act::TradeDown)
            inv.reserve(tradeRow,inv.tray[tradeRow].quantity-1);
    }

    void Farm::menu(int key)
    {
        if (listOpen)
        {
            const int count=int(menuRows.size());
            if (key>=GLFW_KEY_1 && key<GLFW_KEY_1+count) runListRow(menuRows[key-GLFW_KEY_1].act);
            else if (key==GLFW_KEY_UP || key==GLFW_KEY_DOWN)
                listRow=(listRow+(key==GLFW_KEY_UP?-1:1)+count)%count;
            else if (key==GLFW_KEY_E || key==GLFW_KEY_ENTER || key==GLFW_KEY_KP_ENTER)
                runListRow(menuRows[listRow].act);
            else if (key==GLFW_KEY_ESCAPE || key==GLFW_KEY_Q) listOpen=false;
            return;
        }
        if (key==GLFW_KEY_Q) return openActions();
        if (key>=GLFW_KEY_1 && key<=GLFW_KEY_8)
        {
            const int belt=key-GLFW_KEY_1;
            if (hovered>=0) move(hovered,belt,0);
            else inv.selected=belt;
            return;
        }
        const int first=page*Inventory::page;
        if (key==GLFW_KEY_P && inv.capacity>Inventory::page && !selling && !storage) { page=1-page; hovered=page*Inventory::page; return; }
        if (key==GLFW_KEY_TAB && (storage || selling))
        {
            hovered=hovered>=Inventory::storage?first:storage?Inventory::storage:Inventory::sale+tradeRow;
            return;
        }
        if (key==GLFW_KEY_LEFT || key==GLFW_KEY_RIGHT || key==GLFW_KEY_UP || key==GLFW_KEY_DOWN)
        {
            if (hovered<0) hovered=first;
            const int start=hovered>=Inventory::sale?Inventory::sale:hovered>=Inventory::storage?Inventory::storage:first;
            const int count=start==Inventory::sale?4:Inventory::page;
            const int step=(key==GLFW_KEY_UP || key==GLFW_KEY_DOWN)?std::min(count,Inventory::belt):1;
            hovered=start+(hovered-start+count+((key==GLFW_KEY_UP || key==GLFW_KEY_LEFT)?-step:step))%count;
            if (hovered>=Inventory::sale) tradeRow=hovered-Inventory::sale;
            return;
        }
        if (key==GLFW_KEY_E || key==GLFW_KEY_R)
        {
            if (hovered<0) hovered=first;
            if (key==GLFW_KEY_E && !storage && !selling && inv.display(hovered).item==Soup) eat(hovered);
            else if (key==GLFW_KEY_E && !storage && !selling && hovered<Inventory::belt) inv.selected=hovered;
            else if (inv.display(hovered).item!=Empty) quick(hovered);
            return;
        }
        if (selling) return;
        if (key==GLFW_KEY_TAB) runListRow(Act::Filter);
        if (key==GLFW_KEY_C) runListRow(Act::Chest);
    }
}
