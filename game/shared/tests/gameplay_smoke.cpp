#include "gameplay.h"
#include <stdexcept>
#include <GLFW/glfw3.h>
#include <fstream>
#include <chrono>

using namespace Narusaka;
using Controls::Action;
using Controls::Mode;

int main(int argc,char** argv)
{
    namespace fs=std::filesystem;
    if (argc!=2 || !Controls::loadBindings(argv[1])) throw std::runtime_error("Invalid published bindings");
    for (int key:std::initializer_list<int>{GLFW_KEY_F2,GLFW_KEY_F7,GLFW_KEY_F10,'F','H','I','J','M','T','R'})
        if (Controls::keyboard(Mode::World,key).action!=Action::None) throw std::runtime_error("Legacy world shortcut");
    if (Controls::keyboard(Mode::World,'E').action!=Action::Interact || Controls::keyboard(Mode::Quick,'E').action!=Action::Confirm ||
        Controls::keyboard(Mode::Sizing,GLFW_KEY_KP_ADD).key!='=' || Controls::keyboard(Mode::Sizing,GLFW_KEY_KP_SUBTRACT).key!='-' ||
        Controls::mouse(Mode::World,1).action!=Action::More || Controls::wheel(Mode::World,-1).action!=Action::NextSlot)
        throw std::runtime_error("Device or mode mapping");
    const auto tmp=fs::temp_directory_path()/("gameplay-bindings-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(tmp/"ui");
    const auto file=tmp/"ui/input-bindings.json";
    std::ofstream(file)<<R"({"axes":{"turnSpeed":2},"bindings":[{"id":"interact","action":"Interact","modes":"world","key":"G"}]})";
    if (!Controls::loadBindings(tmp) || Controls::keyboard(Mode::World,'E').action!=Action::None || Controls::hints("{confirm}")!="G")
        throw std::runtime_error("Rebinding retained old control or legend");
    std::ofstream(file)<<R"({"axes":{"turnSpeed":2},"bindings":[{"id":"a","action":"Confirm","modes":"world","key":"G"},{"id":"b","action":"Menu","modes":"explore","key":"G"}]})";
    if (Controls::loadBindings(tmp) || Controls::keyboard(Mode::World,'G').action!=Action::Interact)
        throw std::runtime_error("Conflicting reload replaced valid controls");
    fs::remove_all(tmp);
    GameplayActions actions;
    ActionContext ctx{{Target::Plot,"south"},{HeldItem::Kind::Item,"hoe",{}}};
    std::vector<ActionResult> events;
    actions.subscribe([&](const auto& event){events.push_back(event);});
    int uses=0;
    actions.bind(Action::UseHeld,{Tag::UsableItem,[&](const auto&,auto) {
        ++uses;
        ctx.set(Tag::Busy);
        actions.submit({Action::Inventory});
        return true;
    },[](const auto& state){return !state.has(Tag::Seated);}});
    actions.bind(Action::Inventory,{{},[](const auto&,auto){return true;},{}});
    auto drain=[&]{actions.drain([&]{return ctx;});};
    auto use=[&]{actions.submit({Action::UseHeld},ctx.target);};
    use();drain();
    if (uses || events.back().check!=ActionCheck::MissingCapability) throw std::runtime_error("Missing tool accepted");
    ctx.set(Tag::UsableItem);
    auto seated=ctx;
    seated.set(Tag::Seated);
    if (actions.canExecute(Action::UseHeld,seated)!=ActionCheck::MissingCapability) throw std::runtime_error("Seated tool use");
    use();ctx.target.id="north";drain();
    if (uses || events.back().check!=ActionCheck::TargetChanged || events.back().target.id!="south")
        throw std::runtime_error("Queued use moved to another plot");
    use();drain();
    if (uses!=1 || events.size()!=3 || events.back().phase!=ActionPhase::Started) throw std::runtime_error("Nested action ran immediately");
    drain();actions.update(true);
    if (events.size()!=4 || events.back().check!=ActionCheck::Busy) throw std::runtime_error("Concurrent inventory access");
    ctx.set(Tag::Busy,false);ctx.target.id="south";
    if (actions.canExecute(Action::UseHeld,ctx)!=ActionCheck::Allowed) throw std::runtime_error("Busy flag outlived work");
    actions.update(false);actions.update(false);
    if (events.size()!=5 || events.back().phase!=ActionPhase::Completed || events.back().target.id!="north")
        throw std::runtime_error("Completion lost its original target");
    use();drain();actions.reset();drain();actions.update(false);
    if (events.size()!=7 || events.back().phase!=ActionPhase::Interrupted) throw std::runtime_error("Exit left work queued");

    UIStack ui;
    ui.show({Layer::World,Mode::Home,true,false,false,true});
    ui.show({Layer::Inventory,Mode::Inventory});
    ui.show({Layer::InventoryActions,Mode::Quick});
    ui.show({Layer::Help,Mode::Quick,false,true,true});
    ui.show({Layer::Inventory,Mode::Inventory});
    if (!ui.top().pause || !ui.top().cursor || ui.top().movement) throw std::runtime_error("Help lost focus");
    ui.dismiss(Layer::Help);
    if (ui.top().layer!=Layer::InventoryActions || ui.top().pause) throw std::runtime_error("Back skipped actions");
    ui.dismiss(Layer::InventoryActions);
    if (ui.top().mode!=Mode::Inventory) throw std::runtime_error("Back skipped inventory");
    ui.dismiss(Layer::Inventory);
    if (!ui.top().movement || ui.top().cursor || ui.top().mode!=Mode::Home) throw std::runtime_error("Exploration lost input");
    ui.reset();
    if (ui.top().mode!=Mode::World) throw std::runtime_error("Home controls leaked across levels");
}
