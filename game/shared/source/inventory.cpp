#include "inventory.h"
#include "runtime/function/story/story.h"
#include <algorithm>
#include <tuple>

namespace Narusaka
{
    namespace
    {
        bool same(Stack a,Stack b)
        {
            return a.item==b.item && a.quality==b.quality && a.durability==b.durability;
        }
        bool reserved(const Inventory& inv,int i)
        {
            for (auto r:inv.tray) if (r.slot==i) return true;
            return false;
        }
        Stack& cell(Inventory& inv,int i) { return i<Inventory::storage ? inv.slots[i] : inv.chest[i-Inventory::storage]; }
        void take(Stack& s,int n) { if (!(s.quantity-=n)) s={}; }
        // Preflight the entire destination before mutating either container.
        bool put(Inventory& inv,Stack s,int first,int end)
        {
            int limit=inv.defs[s.item].limit,room=0;
            for (int i=first;i<end && room<s.quantity;++i)
            {
                auto& d=cell(inv,i);
                if (d.item==Empty || same(s,d)) room+=limit-d.quantity;
            }
            if (room<s.quantity) return false;
            for (bool empty:{false,true}) for (int i=first;i<end && s.quantity;++i)
            {
                auto& d=cell(inv,i);
                if (empty ? d.item!=Empty : !same(s,d)) continue;
                int n=std::min(s.quantity,limit-d.quantity);
                if (empty) d={s.item,0,s.quality,s.durability};
                d.quantity+=n;
                s.quantity-=n;
            }
            return true;
        }
    }

    bool Inventory::craft(Item output,Piccolo::StoryRuntime& story)
    {
        if (output<0 || size_t(output)>=defs.size() || defs[output].recipe.empty()) return false;
        const auto before=slots;
        Json::object changes;
        for (const auto& input:defs[output].recipe)
        {
            int i=0;
            while (i<capacity && (slots[i].item==Empty || defs[slots[i].item].id!=input || reserved(*this,i))) ++i;
            if (!remove(i,1)) { slots=before; return false; }
            changes[input]=changes[input].int_value()-1;
        }
        changes[defs[output].id]=1;
        if (add({output,1,0,defs[output].durability}) && story.exchange(changes)) return true;
        slots=before;
        return false;
    }

    bool Inventory::transfer(int from,int to,int quantity,bool storing,bool selling,Piccolo::StoryRuntime& story)
    {
        auto execute=[&] {return to<0 ? quick(from,storing,selling) : move(from,to,quantity);};
        if (!storing || (to>=0 && (from<storage)==(to<storage))) return execute();
        const auto before=slots;
        const auto stored=chest;
        if (!execute()) return false;
        Json::object changes;
        auto account=[&](Stack stack,int sign) {
            if (stack.item==Empty) return;
            auto& value=changes[defs[stack.item].id];
            value=value.int_value()+sign*stack.quantity;
        };
        for (int i=0;i<capacity;++i)
        {
            if (before[i].item==slots[i].item && before[i].quantity==slots[i].quantity) continue;
            account(before[i],-1);
            account(slots[i],1);
        }
        if (changes.empty() || story.exchange(changes)) return true;
        slots=before;
        chest=stored;
        return false;
    }

    int Inventory::count(Item item) const
    {
        int n=0;
        for (int i=0;i<capacity;++i) if (slots[i].item==item) n+=slots[i].quantity;
        return n;
    }
    int Inventory::price(Stack s) const { return s.item==Empty ? 0 : defs[s.item].price*(4+s.quality)/4; }
    bool Inventory::add(Stack s)
    {
        return s.item>=0 && int(s.item)<int(defs.size()) && s.quantity>0 && s.quality>=0 && s.quality<=2 &&
            s.durability>=0 && s.durability<=defs[s.item].durability && put(*this,s,0,capacity);
    }
    bool Inventory::remove(int i,int n)
    {
        if (i<0 || i>=capacity || n<=0 || n>slots[i].quantity || reserved(*this,i)) return false;
        take(slots[i],n);
        return true;
    }
    void Inventory::refillBelt(int i,Item item)
    {
        if (i<0 || i>=belt || slots[i].item!=Empty) return;
        for (int j=belt;j<capacity;++j) if (slots[j].item==item && !reserved(*this,j))
        { std::swap(slots[i],slots[j]); return; }
    }
    Stack Inventory::display(int i) const
    {
        if (i<0 || i>=sale+int(tray.size())) return {};
        if (i>=sale)
        {
            const auto r=tray[i-sale];
            if (r.slot<0) return {};
            auto s=slots[r.slot];
            s.quantity=r.quantity;
            return s;
        }
        if (i>=storage) return chest[i-storage];
        if (i>=capacity) return {};
        auto s=slots[i];
        for (auto r:tray) if (r.slot==i) take(s,r.quantity);
        return s;
    }
    bool Inventory::reserve(int row,int n)
    {
        if (row<0 || row>=int(tray.size()) || n<0) return false;
        auto& r=tray[row];
        if (r.slot<0 || n>slots[r.slot].quantity) return false;
        if (n) r.quantity=n;
        else r={};
        return true;
    }
    bool Inventory::move(int from,int to,int n)
    {
        auto valid=[&](int i){return i>=0 && (i<capacity || (i>=storage && i<sale+int(tray.size())));};
        if (!valid(from) || !valid(to) || from==to || n<0) return false;
        Stack s=display(from);
        if (s.item==Empty || n>s.quantity) return false;
        if (!n) n=s.quantity;
        if (from>=sale)
        {
            if (to>=sale) { std::swap(tray[from-sale],tray[to-sale]); return true; }
            return to<capacity && reserve(from-sale,s.quantity-n);
        }
        if (to>=sale)
        {
            if (from>=capacity || !price(s)) return false;
            auto& r=tray[to-sale];
            if (r.slot==from) return reserve(to-sale,r.quantity+n);
            if (r.slot!=-1 || reserved(*this,from)) return false;
            r={from,n};
            return true;
        }
        if (reserved(*this,from) || reserved(*this,to)) return false;
        auto& a=cell(*this,from);
        auto& b=cell(*this,to);
        if (b.item!=Empty && !same(a,b))
        {
            if (a.quantity!=n) return false;
            std::swap(a,b);
            return true;
        }
        n=std::min(n,defs[a.item].limit-b.quantity);
        if (!n) return false;
        if (b.item==Empty) b={a.item,0,a.quality,a.durability};
        b.quantity+=n;
        take(a,n);
        return true;
    }
    bool Inventory::quick(int i,bool storing,bool selling)
    {
        auto s=display(i);
        if (s.item==Empty) return false;
        if (selling)
        {
            if (i>=sale) return reserve(i-sale,0);
            for (int j=0;j<int(tray.size());++j) if (tray[j].slot==i) return move(i,sale+j,0);
            for (int j=0;j<int(tray.size());++j) if (tray[j].slot<0) return move(i,sale+j,0);
            return false;
        }
        if (i>=sale || reserved(*this,i) || (!storing && i>=storage)) return false;
        int first=0,end=capacity;
        if (storing && i<storage) { first=storage; end=sale; }
        if (!storing) { if (i<belt) first=belt; else end=belt; }
        if (!put(*this,s,first,end)) return false;
        cell(*this,i)={};
        return true;
    }
    void Inventory::gather(int i)
    {
        auto s=display(i);
        if (i>=sale || s.item==Empty || reserved(*this,i)) return;
        for (int j=i<storage?0:storage;j<(i<storage?capacity:sale);++j)
            if (j!=i && same(s,cell(*this,j))) move(j,i,0);
    }
    void Inventory::sort()
    {
        for (auto r:tray) if (r.slot>=0) return;
        int start=locked?belt:0;
        auto begin=slots.begin()+start;
        std::sort(begin,slots.begin()+capacity,[](Stack a,Stack b) {
            if (b.item==Empty) return a.item!=Empty;
            return a.item!=Empty && std::tie(a.item,a.quality,a.durability)<std::tie(b.item,b.quality,b.durability);
        });
        int out=start;
        for (int i=start;i<capacity && slots[i].item!=Empty;++i)
        {
            auto s=slots[i];
            if (out>start && same(s,slots[out-1]))
            {
                int n=std::min(s.quantity,defs[s.item].limit-slots[out-1].quantity);
                slots[out-1].quantity+=n;
                s.quantity-=n;
            }
            if (s.quantity) slots[out++]=s;
        }
        std::fill(slots.begin()+out,slots.begin()+capacity,Stack{});
    }
    int Inventory::total() const
    {
        int amount=0;
        for (auto r:tray) if (r.slot>=0) amount+=price(slots[r.slot])*r.quantity;
        return amount;
    }
    bool Inventory::sell(Piccolo::StoryRuntime& story)
    {
        const int amount=total();
        if (!amount) return false;
        Json::object changes;
        for (auto r:tray) if (r.slot>=0)
        {
            auto& delta=changes[defs[slots[r.slot].item].id];
            delta=delta.int_value()-r.quantity;
        }
        if (!story.exchange(changes,amount)) return false;
        for (auto r:tray) if (r.slot>=0) take(slots[r.slot],r.quantity);
        tray={};
        return true;
    }
}
