#include "farm.h"
#include "runtime/function/story/story.h"
#include "runtime/function/render/window_system.h"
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
        const auto execute=[&] { return to<0 ? inv.quick(from,storage,selling) : inv.move(from,to,quantity); };
        if (!storage || (to>=0 && (from<Inventory::maximum)==(to<Inventory::maximum)))
        {
            if (!execute()) return message(selling ? "请检查售价、数量和预留格" : "没有可用格子");
            if (!selling) sync();
            else if (to>=72) tradeRow=to-72;
            else if (selling && to<0)
                for (int i=0;i<4;++i) if (inv.tray[i].slot==from) tradeRow=i;
            return;
        }
        const auto slots=inv.slots;
        const auto chest=inv.chest;
        if (!execute()) return message("无法转移 · 请检查剩余空间");
        // A swap can affect two different item totals, while a quick move can span several stacks.
        Json::object changes;
        auto account=[&](Stack stack,int sign) {
            if (stack.item==Empty) return;
            auto& value=changes[inv.defs[stack.item].id];
            value=value.int_value()+sign*stack.quantity;
        };
        for (int i=0;i<inv.capacity;++i)
        {
            if (slots[i].item==inv.slots[i].item && slots[i].quantity==inv.slots[i].quantity) continue;
            account(slots[i],-1);
            account(inv.slots[i],1);
        }
        if (!changes.empty() && !state->exchange(changes))
        {
            inv.slots=slots;
            inv.chest=chest;
            message("无法转移，物品已保留");
        }
    }

    void Farm::sell()
    {
        const int amount=inv.total();
        if (!selling || !amount) return;
        if (!inv.sell(*state)) return message("无法结算，物品已保留");
        dragging=-1;
        message("已售出  +"+std::to_string(amount)+" 元");
    }

    bool Farm::craft(Item output,Item a,Item b)
    {
        const int first=findSlot(inv,a),second=findSlot(inv,b);
        if (first<0 || second<0)
        {
            message(std::string("需要 ")+label(a)+" ×1 + "+label(b)+" ×1");
            return false;
        }
        const auto slots=inv.slots;
        inv.remove(first,1);
        inv.remove(second,1);
        const auto& def=inv.defs[output];
        if (!inv.add({output,1,0,def.durability}) ||
            !state->exchange({{inv.defs[a].id,-1},{inv.defs[b].id,-1},{def.id,1}}))
        {
            inv.slots=slots;
            message("制作失败 · 请检查背包空间");
            return false;
        }
        message("制成了"+def.name);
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

    void Farm::menu(int key)
    {
        if (key>=GLFW_KEY_1 && key<=GLFW_KEY_8)
        {
            const int belt=key-GLFW_KEY_1;
            if (hovered>=0) move(hovered,belt,0);
            else inv.selected=belt;
            return;
        }
        if (key==GLFW_KEY_P && inv.capacity>Inventory::page) { page=1-page; hovered=-1; return; }
        if (selling) return;
        switch (key)
        {
        case GLFW_KEY_C: storage=!storage; hovered=-1; filter=0; break;
        case GLFW_KEY_S:
            inv.sort();
            message(inv.locked ? "已整理 · 快捷栏保持不变" : "已整理全部物品");
            sync();
            break;
        case GLFW_KEY_L: inv.locked=!inv.locked; message(inv.locked ? "快捷栏已锁定" : "整理时将包含快捷栏"); break;
        case GLFW_KEY_U:
            if (inv.capacity==Inventory::maximum) return message("背包已达最大容量");
            if (!state->exchange({},-100)) return message("扩容需要 100 元");
            inv.capacity=Inventory::maximum;
            message("背包已扩至 48 格 · P 翻页");
            break;
        case GLFW_KEY_T:
            for (auto& slot:inv.slots)
                if (slot.item!=Empty) slot.durability=inv.defs[slot.item].durability;
            message("随身工具已修复");
            break;
        case GLFW_KEY_X: eat(hovered>=0 ? hovered : findSlot(inv,Soup)); break;
        case GLFW_KEY_F: craft(Soup,Turnip,Carrot); break;
        case GLFW_KEY_G:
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
            else if (craft(Apron,Wood,Stone)) message("制成围裙 · 再按 G 装备");
            break;
        }
    }
}
