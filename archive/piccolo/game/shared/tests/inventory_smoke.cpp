#include "item_catalog.h"
#include "runtime/function/story/story.h"
#include <fstream>
#include <stdexcept>
using namespace Narusaka;
int main(int argc,char** argv)
{
    Inventory inv;
    std::string error;
    if (argc!=2 || !inv.load(argv[1],error)) throw std::runtime_error(error);
    if (inv.defs[Hoe].action!="hoe" || inv.defs[Soup].recipe!=std::vector<std::string>{"turnip","carrot"})
        throw std::runtime_error("Missing farm rules");
    std::ifstream catalog(argv[1]);
    const auto rows=Json::parse(std::string(std::istreambuf_iterator<char>(catalog),{}),error).array_items();
    auto reject=[&](Item id,const char* field,Json value) {
        auto bad=rows;
        auto def=bad[id].object_items();
        def[field]=value;
        bad[id]=def;
        if (parseCatalog(bad,inv.defs,error) || inv.defs[Hoe].action!="hoe" || inv.defs[Soup].recipe.front()!="turnip")
            throw std::runtime_error("Invalid catalog replaced working rules");
    };
    reject(Hoe,"action","unknown");
    reject(Stone,"action","water");
    reject(Soup,"recipe",Json::array{"missing"});
    reject(Apron,"recipe",Json::array{});
    error.clear();
    int limit=inv.defs[Turnip].limit;
    if (!inv.add({Turnip,limit+3}) || inv.slots[0].quantity!=limit || inv.slots[1].quantity!=3 ||
        !inv.move(0,2,5) || !inv.move(1,0,0) || inv.slots[0].quantity!=limit-2)
        throw std::runtime_error("Stack merge lost units");
    inv.gather(0);
    if (inv.slots[0].quantity!=limit || inv.slots[2].quantity!=3 || !inv.quick(2,false,false) || inv.slots[8].quantity!=3)
        throw std::runtime_error("Gather or quick transfer failed");
    if (!inv.move(0,72,2) || inv.display(0).quantity!=limit-2 || inv.move(0,3,0) || inv.remove(0,1) ||
        inv.reserve(0,limit+1) || !inv.reserve(0,3) || inv.total()!=108 || !inv.move(72,75,0) || !inv.reserve(3,0))
        throw std::runtime_error("Invalid sale reservation");
    if (!inv.quick(0,true,false) || inv.count(Turnip)!=3 || inv.chest[0].quantity!=limit || !inv.quick(48,true,false))
        throw std::runtime_error("Storage lost goods");
    if (!inv.add({Turnip,2,2}) || inv.price({Turnip,1,2})!=54 || !inv.add({Hoe,1,0,0}))
        throw std::runtime_error("Quality or durability rejected");
    const auto before=inv.snapshot();
    if (inv.add({Stone,999999}) || before!=inv.snapshot()) throw std::runtime_error("Partial overflow");
    inv.sort();
    if (inv.slots[0].quantity!=3 || inv.slots[1].quality!=2 || inv.slots[2].durability) throw std::runtime_error("Locked belt changed");
    inv.locked=false; inv.sort();
    if (inv.slots[0].item!=Hoe || inv.slots[1].quantity!=limit || inv.slots[3].quality!=2) throw std::runtime_error("Sort mixed quality");
    auto invalid=before.object_items(); invalid["selected"]=8;
    if (inv.restore(invalid) || inv.slots[0].item!=Hoe || !inv.restore(before) || inv.snapshot()!=before)
        throw std::runtime_error("Non-atomic restore");
    Piccolo::StoryRuntime story;
    std::ifstream script(std::filesystem::path(argv[1]).parent_path()/"scripts/kitayama_story.json");
    auto definition=Json::parse(std::string(std::istreambuf_iterator<char>(script),{}),error);
    if (!error.empty() || !story.load(definition,error)) throw std::runtime_error(error);
    if (!inv.move(0,72,2) || inv.sell(story) || inv.snapshot()!=before || inv.total()!=72)
        throw std::runtime_error("Rejected transaction consumed goods");
    if (!story.exchange({{"turnip",2}},0) || !inv.sell(story) || inv.sell(story) || story.money()!=72 || inv.slots[0].quantity!=1)
        throw std::runtime_error("Partial sale not settled exactly once");
    if (!inv.remove(0,1)) throw std::runtime_error("Unable to empty belt slot");
    inv.refillBelt(0,Turnip);
    if (inv.slots[0].quantity!=limit || inv.slots[8].item!=Empty) throw std::runtime_error("Belt refill duplicated goods");
    Inventory kitchen;
    kitchen.defs=inv.defs;
    if (!kitchen.add({Wood,1}) || !kitchen.add({Stone,1}) || kitchen.craft(Apron,story) ||
        kitchen.transfer(0,Inventory::storage,1,true,false,story) || kitchen.count(Wood)!=1 || kitchen.count(Stone)!=1 ||
        kitchen.chest[0].item!=Empty || kitchen.count(Apron)) throw std::runtime_error("Rejected exchange mutated containers");
    if (!story.exchange({{"wood",1},{"stone",1}}) || !kitchen.craft(Apron,story) || kitchen.count(Wood) || kitchen.count(Stone) ||
        kitchen.count(Apron)!=1 || story.items().at("apron").int_value()!=1) throw std::runtime_error("Recipe not settled atomically");
    Inventory produce;
    produce.defs=inv.defs;
    int revenue=story.money();
    for (Item crop : {Tomato,Corn,Cabbage,Pumpkin})
    {
        const auto& d=produce.defs[crop];
        revenue+=d.price;
        if (d.price<=0 || !story.exchange({{d.id,1}}) || !produce.add({crop,1}) || !produce.move(0,72,1) ||
            !produce.sell(story) || story.money()!=revenue || produce.count(crop)) throw std::runtime_error(d.id);
    }
}
