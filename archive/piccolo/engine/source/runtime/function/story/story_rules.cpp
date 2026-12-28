#include "story.h"
#include <algorithm>

namespace Piccolo
{
    using namespace StoryDetail;

    bool StoryRuntime::restoreWorld(const Json& saved)
    {
        const auto& defaults=m_definition["world"];
        m_world.money=defaults["money"].int_value();
        if (defaults["weather"].is_string()) m_world.weather=defaults["weather"].string_value();
        if (saved.is_null()) return true;
        if (!integer(saved["money"]) || !identifier(saved["weather"].string_value()) ||
            (!m_definition["climate"].is_null() && !has(m_definition["climate"],saved["weather"].string_value()))) return false;
        for (auto key:{"affection","stock","fired"}) if (!saved[key].is_object()) return false;
        for (const auto& [id,value]:saved["affection"].object_items())
            if (!has(m_definition["profiles"],id) || !integer(value) || value.int_value()>100) return false;
        for (const auto& [id,goods]:saved["stock"].object_items())
        {
            if (!goods.is_object() || !has(m_definition["shops"],id)) return false;
            for (const auto& [item,n]:goods.object_items())
                if (!has(m_definition["shops"][id]["stock"],item) || !integer(n)) return false;
        }
        for (const auto& [id,value]:saved["fired"].object_items())
            if (!has(m_definition["rules"],id) || !integer(value) || value.number_value()>=endTime/day) return false;
        m_world={saved["money"].int_value(),saved["weather"].string_value(),saved["affection"].object_items(),
                 saved["stock"].object_items(),saved["fired"].object_items()};
        return true;
    }

    bool StoryRuntime::isNight() const
    {
        const auto& world=m_definition["world"];
        const auto hour=hourOfDay();
        return hour<(has(world,"sunrise") ? world["sunrise"].number_value() : 6.) ||
               hour>=(has(world,"sunset") ? world["sunset"].number_value() : 18.5);
    }

    int StoryRuntime::affection(const std::string& id) const
    {
        const auto found=m_world.affection.find(id);
        return found==m_world.affection.end() ? m_definition["profiles"][id]["affection"].int_value() : found->second.int_value();
    }

    const Json& StoryRuntime::effect(const Json& value) const
    {
        return value["use"].is_string() ? m_definition["effects"][value["use"].string_value()] : value;
    }

    bool StoryRuntime::fire(const std::string& id)
    {
        const auto& event=m_definition["rules"][id];
        const auto& once=event["once"];
        const auto previous=m_world.fired.find(id);
        const int date=int(m_minute/day);
        if (previous!=m_world.fired.end() && (once=="ever" || (once=="day" && previous->second==date))) return false;
        const auto& next=event["next"].string_value();
        if (!canAct({},event,next,m_minute)) return false;
        if (once=="day" || once=="ever") m_world.fired[id]=date;
        act({},event,next);
        return true;
    }

    bool StoryRuntime::signal(const std::string& trigger,const std::string& target)
    {
        if (!m_speaker.empty() || m_timeline.active()) return false;
        bool ran=false;
        for (const auto& [id,event]:m_definition["rules"].object_items())
        {
            if (event["trigger"]!=trigger || event["target"]!=target || !fire(id)) continue;
            ran=true;
            if (event["next"].is_string() || m_timeline.active()) break;
        }
        return ran;
    }

    int StoryRuntime::stock(const std::string& shop,const std::string& item) const
    {
        const auto row=m_world.inventory.find(shop);
        if (row!=m_world.inventory.end() && has(row->second,item)) return row->second[item].int_value();
        return m_definition["shops"][shop]["stock"][item].int_value();
    }

    bool StoryRuntime::shopOpen(const std::string& id) const
    {
        const auto& shop=m_definition["shops"][id];
        if (!shop.is_object() || !matchesAt(shop["when"],m_minute)) return false;
        const auto start=parseTime(shop["open"].string_value(),true), end=parseTime(shop["close"].string_value(),true);
        const auto now=m_minute%day;
        return start<end ? now>=start && now<end : now>=start || now<end;
    }

    bool StoryRuntime::exchange(const Json::object& itemDeltas, int moneyDelta)
    {
        if (m_timeline.active() || !m_speaker.empty()) return false;
        for (const auto& [id, delta] : itemDeltas)
            if (!has(m_definition["items"], id) || !integer(delta, -std::numeric_limits<int>::max())) return false;
        const Json changes = Json::object {{"items", itemDeltas}, {"money", moneyDelta}};
        if (!canAct({}, Json::object {{"effects", changes}}, "", m_minute)) return false;
        apply(changes);
        ++m_revision;
        return true;
    }

    bool StoryRuntime::buy(const std::string& shop,const std::string& item,std::string& error)
    {
        const auto count=stock(shop,item);
        const auto price=m_definition["goods"][item]["price"].int_value();
        if (m_timeline.active() || !m_speaker.empty()) error="当前不能购买";
        else if (!shopOpen(shop)) error="尚未营业";
        else if (!count) error="商品已售完";
        else if (price>money()) error="余额不足";
        else if (m_items.count(item) && m_items.at(item).int_value()==std::numeric_limits<int>::max()) error="无法携带更多物品";
        else
        {
            auto row=m_world.inventory[shop].object_items();
            row[item]=count-1;
            m_world.inventory[shop]=std::move(row);
            m_world.money-=price;
            m_items[item]=m_items[item].int_value()+1;
            ++m_revision;
            signal("buy",item);
            error.clear();
            return true;
        }
        return false;
    }
}
