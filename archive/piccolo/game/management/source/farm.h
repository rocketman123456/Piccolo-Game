#pragma once
#include "construction_grid.h"
#include "game_controls.h"
#include "gameplay.h"
#include "inventory.h"
#include "runtime/core/math/vector3.h"
#include "runtime/function/ui/ui_document.h"
#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Piccolo { class Level; class GObject; class StoryRuntime; class AnimationClip; }

namespace Narusaka
{
    constexpr Piccolo::GridAxis fieldAxis{4*cellSize};

    class Farm
    {
    public:
        explicit Farm(std::filesystem::path directory = {});
        bool save() const;
        void bind(Piccolo::Level& level, Piccolo::StoryRuntime& story);
        void detach();
        // Semantic entry point. True when the request was consumed.
        bool command(Controls::Request request);
        void scroll(double delta);
        void tick(Piccolo::Level& level, float dt);
        void draw(float x,float y,float w,float h);
        bool modal() const { return bag || opening; }
        bool hasTarget() const { return target!=plots.end(); }
        const std::string& targetHint() const { return hint; }
        void setInteractionHint(const std::string& text) { interactionHint=text; }
        // Modal, a running gesture, or a use queued for the next tick.
        bool busy() const { return modal() || action!=nullptr || use; }
        bool canUseHeld() const { return !heldHint().empty(); }
        int actionCount() const { return int(menuRows.size()); }
        HeldItem heldItem() const;
        std::string targetId() const;
        Piccolo::Vector3 targetPosition() const;
        bool actionsOpen() const { return listOpen; }
        bool wantsCursor() const { return bag; }

    private:
        using Cell = std::pair<int,int>;
        // Rows of the pointer-friendly action list opened with Q / Options.
        enum class Act { Sort, Lock, Chest, Repair, Expand, Page, Filter, Drink, Soup, Apron, Quick, Sell, TradeUp, TradeDown };
        struct MenuRow { Act act; const char* label; };
        std::vector<MenuRow> menuRows;
        void openActions();
        void runListRow(Act act);
        struct Plot
        {
            std::weak_ptr<Piccolo::GObject> object;
            Item obstacle {Empty}, crop {Empty};
            bool cleared {}, tilled {}, wet {};
            int growth {}, quality {};
            float elapsed {};
            const CropSpec* species=nullptr;
            float duration() const { return species->seconds; }
            void refresh() const;
        };
        std::map<Cell,Plot> plots;
        std::vector<Plot*> growing;
        std::map<Cell,Plot>::iterator target;
        std::weak_ptr<Piccolo::GObject> lid, hero, prop;
        Item held {Empty};
        void poseTool(Piccolo::GObject& actor);
        Piccolo::StoryRuntime* state {};
        std::shared_ptr<const Piccolo::AnimationClip> action;
        float phase {}, lidPhase {}, timeout {};
        bool opening {}, use {}, automatic {};
        static const char* actionFor(const Plot& plot);
        static const char* verbFor(const Plot& plot);
        void work(Plot& plot,bool commit=false);
        void animate(const char* name,Item tool=Empty);
        // Ends a running gesture immediately and restores the actor and prop.
        void interrupt();
        std::string heldHint() const;
        const char* toolLabel(const char* action) const;
        void useHeld();
        void drawTarget(float x,float y,float w,float h) const;
        void message(std::string text);
        void open(bool sale);
        void close();
        void refill();
        bool change(Item item,int delta,int quality=0);
        const char* label(Item item) const { return inv.defs[item].name.c_str(); }
        int money() const;
        void move(int from,int to,int quantity);
        void quick(int index);
        void menu(int key);
        bool listOpen=false;
        int listRow=0;
        void sell();
        void restore();
        bool restorePlots(const Json& fields);
        Json pendingPlots;
        mutable std::string lastSave;
        void sync();
        void transfer(int from,int to,int quantity);
        // Crafting inputs come from the catalog recipe; no output is hard-wired here.
        bool craft(Item output);
        void eat(int index);
        Inventory inv;
        std::filesystem::path saveFile;
        std::uint64_t revision=0;
        int energy=0,dragging=-1,hovered=-1;
        int page=0,filter=0,dragQuantity=0,dragButton=0,tradeRow=0;
        bool bag=false,selling=false,storage=false;
        std::string hint,notice,interactionHint;
        Piccolo::UIDocument ui;
        struct RowCache
        {
            std::array<Item,24> items {};
            int first=-1,length=0,selected=-1,hover=-1,trade=-1;
        } slotRows,chestRows,trayRows;
        int displayedMoney=-1;
        bool displayedBag=false;
        void loadUI();
    };
}
