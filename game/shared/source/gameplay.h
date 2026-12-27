#pragma once

#include "game_controls.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace Narusaka
{
    struct HeldItem
    {
        enum class Kind { None, Item, Furniture, Material };
        Kind kind=Kind::None;
        std::string id;
        std::string hint;
    };

    enum class Target { World, Resident, Furniture, Shop, Plot, None };
    struct TargetRef
    {
        Target kind=Target::None;
        std::string id;
        bool operator==(const TargetRef& other) const { return kind==other.kind && id==other.id; }
    };

    // Capabilities describe this moment, not durable world state. Never cache them in a menu row.
    enum class Tag : uint32_t
    {
        Busy=1, Seated=2, Build=4, Decorate=8, Trade=16, Inventory=32, Journal=64,
        Save=128, Navigate=256, Map=512, HasTarget=1024, UsableItem=2048,
        Multiple=4096
    };
    struct ActionContext
    {
        TargetRef target;
        HeldItem held;
        uint32_t tags=0;
        void set(Tag tag,bool on=true) { if (on) tags|=uint32_t(tag); else tags&=~uint32_t(tag); }
        bool has(Tag tag) const { return (tags & uint32_t(tag))!=0; }
    };
    enum class ActionCheck { Allowed, Busy, MissingCapability, TargetChanged, Unsupported, Rejected };
    enum class ActionPhase { Rejected, Started, Completed, Interrupted };
    struct ActionResult
    {
        Controls::Action action;
        ActionPhase phase;
        ActionCheck check;
        TargetRef target;
    };
    struct GameplayAction
    {
        std::optional<Tag> requiresTag;
        std::function<bool(const ActionContext&,Controls::Request)> execute;
        std::function<bool(const ActionContext&)> available;
    };

    class GameplayActions
    {
    public:
        using Action=Controls::Action;
        using Observer=std::function<void(const ActionResult&)>;
        void bind(Action action,GameplayAction rule);
        void subscribe(Observer observer) { observers.push_back(std::move(observer)); }
        ActionCheck canExecute(Action action,const ActionContext& context) const;
        void submit(Controls::Request request,std::optional<TargetRef> expected={});
        void drain(const std::function<ActionContext()>& current);
        void update(bool busy);
        void reset();
    private:
        struct Pending { Controls::Request request; std::optional<TargetRef> expected; };
        std::map<Action,GameplayAction> rules;
        std::deque<Pending> queue;
        std::deque<Observer> observers;
        std::optional<ActionResult> ongoing;
        void emit(const ActionResult& event) const;
    };

    enum class Layer { World, Story, Journal, Inventory, Room, Map, InventoryActions, RoomActions, Menu, Help, Count };
    struct Surface
    {
        Layer layer;
        Controls::Mode mode;
        bool movement=false, cursor=true, pause=false, hud=false;
    };
    class UIStack
    {
    public:
        UIStack() { show({Layer::World,Controls::Mode::World,true,false,false,true}); }
        void show(Surface surface);
        void dismiss(Layer layer);
        void sync(bool visible,Surface surface) { if (visible) show(surface); else dismiss(surface.layer); }
        const Surface& top() const { return entries[count-1]; }
        void reset() { count=1; entries[0]={Layer::World,Controls::Mode::World,true,false,false,true}; }
    private:
        std::array<Surface,size_t(Layer::Count)> entries{};
        size_t count=0;
    };
}
