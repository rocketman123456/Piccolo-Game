#include "game_runtime.h"
#include "game_controls.h"
#include "runtime/function/ui/ui_manager.h"
#include "runtime/function/input/input_system.h"
#include "runtime/engine.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/character/character.h"
#include "runtime/function/render/window_system.h"
#include "runtime/function/render/render_system.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <imgui.h>
#include <imgui_internal.h>
#include <cmath>

namespace Narusaka
{
    using namespace Piccolo;


    void GameRuntime::checkpoint()
    {
        if (m_feature && !m_feature->save()) LOG_ERROR("无法保存玩法进度");
        if (auto level = m_level.lock(); m_session && level)
            m_session->checkpoint(*level);
    }

    bool GameRuntime::overview() const
    {
        if (m_session) return m_session->demo().map().overview();
        return m_exploration ? m_exploration->map().overview() : m_map && m_map->overview();
    }

    void GameRuntime::collectTargets(Level& level)
    {
        m_targets.clear();
        auto player=level.getCurrentActiveCharacter().lock();
        if (!player) { m_selected={}; m_manual=false; return; }
        const auto foot=player->getPosition(), forward=player->getRotation()*Vector3::NEGATIVE_UNIT_Y;
        auto add=[&](Target target,Vector3 point,std::string id,float priority) {
            const auto delta=point-foot;
            const float distance=delta.length();
            const float score=distance-.45f*forward.dotProduct(delta)/std::max(.01f,distance)-priority;
            m_targets.push_back({{target,std::move(id)},score});
        };
        const auto& world=level.interactions();
        for (auto index:world.targets()) add(Target::World,world.config(index).m_center,world.targetId(index),0.f);
        if (auto* demo=m_session?&m_session->demo():m_exploration.get())
            for (const auto& [id,point]:demo->targets()) add(Target::Resident,point,id,.15f);
        for (auto& id:m_rooms.targetIds())
        {
            const auto position=m_rooms.targetPosition(id);
            add(Target::Furniture,position,std::move(id),.05f);
        }
        if (m_session)
            for (const auto& [id,point]:m_session->targets()) add(Target::Shop,point,id,.1f);
        if (m_feature && m_feature->hasTarget())
            add(Target::Plot,m_feature->targetPosition(),m_feature->targetId(),m_feature->canUseHeld()?.55f:0.f);
        std::sort(m_targets.begin(),m_targets.end(),[](const Candidate& a,const Candidate& b) {
            if (a.score!=b.score) return a.score<b.score;
            if (a.ref.kind!=b.ref.kind) return a.ref.kind<b.ref.kind;
            return a.ref.id<b.ref.id;
        });
        for (const auto& candidate:m_targets)
            if (candidate.ref==m_selected && (m_manual || candidate.score<=m_targets.front().score+.12f) &&
                selectTarget(level,candidate.ref)) return;
        m_manual=false;
        for (const auto& candidate:m_targets) if (selectTarget(level,candidate.ref)) return;
        selectTarget(level,{});
    }

    bool GameRuntime::selectTarget(Level& level,const TargetRef& ref)
    {
        auto* demo=m_session?&m_session->demo():m_exploration.get();
        auto select=[&](Target kind,std::string_view id) {
            switch (kind)
            {
            case Target::World: return level.interactions().selectTarget(id);
            case Target::Resident: return demo && demo->selectTarget(id);
            case Target::Furniture: return m_rooms.selectTarget(id);
            case Target::Shop: return m_session && m_session->selectTarget(id);
            case Target::Plot: return m_feature && m_feature->hasTarget() && m_feature->targetId()==id;
            default: return true;
            }
        };
        if (!select(ref.kind,ref.id)) return false;
        if (ref.kind!=m_selected.kind) select(m_selected.kind,{});
        m_selected=ref;
        return true;
    }

    void GameRuntime::cycleTarget()
    {
        auto level=m_level.lock();
        if (!level) return;
        for (size_t i=0;i<m_targets.size();++i)
            if (m_targets[i].ref==m_selected)
            {
                m_manual=selectTarget(*level,m_targets[(i+1)%m_targets.size()].ref);
                return;
            }
    }

    bool GameRuntime::interact()
    {
        auto level=m_level.lock();
        if (!level || !selectTarget(*level,m_selected)) return false;
        switch (interaction())
        {
        case Target::Resident: queueAction(StreetDemo::Action::Talk);return true;
        case Target::Furniture: return m_rooms.command({Action::Interact});
        case Target::Shop: return m_session->openShop();
        case Target::Plot: return m_feature->command({Action::Interact});
        case Target::World: g_runtime_global_context.m_input_system->requestInteraction();return true;
        default: return false;
        }
    }

    HeldItem GameRuntime::heldItem() const
    {
        if (m_rooms.modal()) return m_rooms.heldItem();
        return m_feature?m_feature->heldItem():HeldItem{};
    }

    std::string GameRuntime::interactionHint() const
    {
        const auto target=interaction();
        std::string hint;
        const auto* demo=m_session ? &m_session->demo() : m_exploration.get();
        if (target==Target::World)
        {
            hint=m_level.lock()->interactions().targetPrompt();
            if (hint.rfind("[E]",0)!=0) hint="[E] "+hint;
            hint=Controls::hints(hint);
        }
        if (target==Target::Resident)
        {
            const auto& id=demo->nearby();
            const auto& data=demo->story().definition();
            const auto& profile=data["profiles"][id]["label"].string_value();
            const auto& name=profile.empty() ? data["residents"][id]["label"].string_value() : profile;
            hint=Text::get("world.talk",{{"name",name.empty()?id:name}});
        }
        if (target==Target::Shop)
        {
            const auto& shop=demo->story().definition()["shops"][m_session->shop()];
            hint=Text::get("world.shop",{{"name",shop["label"].string_value()}});
            if (!demo->story().shopOpen(m_session->shop()))
                hint+="  "+shop["open"].string_value()+" - "+shop["close"].string_value();
        }
        if (target==Target::Furniture && m_rooms.hasTarget()) hint=Controls::hints(m_rooms.targetHint());
        if (target==Target::Plot) hint=Controls::hints(m_feature->targetHint());
        if (m_targets.size()>1) hint+=Text::get("world.next");
        if (target!=Target::None) hint+=Text::get("world.more");
        if (auto held=heldItem();!held.hint.empty()) hint+=Text::get("world.held",{{"action",held.hint}});
        return hint;
    }

    std::vector<GameRuntime::Shortcut> GameRuntime::rowsFor(const Group& group,const ActionContext& ctx,std::vector<Group>& path) const
    {
        std::vector<Shortcut> rows;
        if (std::find(path.begin(),path.end(),group)!=path.end()) return rows;
        path.push_back(group);
        for (const auto& item:m_menuConfig[group]["items"].array_items())
        {
            const auto& id=item.string_value();
            if (auto it=m_commands.find(id);it!=m_commands.end())
            {
                if (m_actions.canExecute(it->second,ctx)==ActionCheck::Allowed)
                    rows.push_back({"quick."+id,it->second,{}});
            }
            else if (!rowsFor(id,ctx,path).empty())
                rows.push_back({m_menuConfig[id]["title"].string_value(),Action::None,id});
        }
        path.pop_back();
        return rows;
    }

    void GameRuntime::openMenu(Group group)
    {
        auto& menu=m_quick.emplace();
        if (group!="root" && group!="files") menu.target=m_selected;
        quickPage(std::move(group));
    }

    void GameRuntime::quickPage(Group group)
    {
        auto& menu=*m_quick;
        std::vector<Group> path;
        menu.rows=rowsFor(group,context(),path);
        if (menu.rows.empty()) { m_quick.reset(); return; }
        if (menu.stack.empty() || menu.stack.back().group!=group) menu.stack.push_back({std::move(group)});
        auto& selected=menu.stack.back().selected;
        selected=std::min(selected,int(menu.rows.size())-1);
        menu.drawn=-1;
    }

    void GameRuntime::quickKey(Action action)
    {
        auto& menu=*m_quick;
        auto& page=menu.stack.back();
        const int count=int(menu.rows.size());
        if (action==Action::Up || action==Action::Down)
            page.selected=(page.selected+count+(action==Action::Up?-1:1))%count;
        else if (action==Action::Cancel && menu.stack.size()>1)
        {
            menu.stack.pop_back();
            quickPage(menu.stack.back().group);
        }
        else if (action==Action::Confirm)
        {
            const auto& row=menu.rows[page.selected];
            if (!row.group.empty()) return quickPage(row.group);
            const Controls::Request request{row.action};
            auto expected=std::move(menu.target);
            m_quick.reset();
            syncFocus();
            run(request,std::move(expected));
        }
        else if (action==Action::Cancel || action==Action::Menu) m_quick.reset();
    }

    void GameRuntime::drawQuick(float x,float y,float w,float h)
    {
        auto& menu=*m_quick;
        const float height=106.f+48.f*menu.rows.size();
        const auto& page=menu.stack.back();
        if (menu.drawn!=page.selected || menu.locale!=Text::locale())
        {
            menu.drawn=page.selected;
            menu.locale=Text::locale();
            m_quick_ui.set("title",Text::get(m_menuConfig[page.group]["title"].string_value()));
            Json::array rows;
            rows.reserve(menu.rows.size());
            for (const auto& row:menu.rows)
            {
                const bool selected=int(rows.size())==page.selected;
                auto label=Text::get(row.label);
                if (!row.group.empty()) label+="   >";
                rows.emplace_back(Json::object{{"text",label},{"background",selected?Json::array{43,113,95}:Json::array{36,56,66}}});
            }
            m_quick_ui.set("items",std::move(rows));
            m_quick_ui.set("height",height);
            m_quick_ui.set("helpY",height-34);
            m_quick_ui.set("backY",height-44);
        }
        m_quick_ui.set("help",Text::get("quick.help"));
        m_quick_ui.set("back",Text::get("room.back"));
        m_quick_ui.draw({x,y},{w,h},true,std::min({1.f,w/420.f,h/(height+24.f)}));
    }

    void GameRuntime::syncFocus()
    {
        using Controls::Mode;
        const bool busy=m_feature && m_feature->busy();
        m_ui.show({Layer::World,m_rooms.editable()?Mode::Home:Mode::World,!busy,false,false,true});
        m_ui.sync(talking() || (m_session && m_session->modal() && !m_session->journal()),{Layer::Story,Mode::Story});
        m_ui.sync(m_session && m_session->journal(),{Layer::Journal,Mode::Journal});
        m_ui.sync(farmMenu(),{Layer::Inventory,Mode::Inventory,false,m_feature && m_feature->wantsCursor()});
        m_ui.sync(farmMenu() && m_feature->actionsOpen(),{Layer::InventoryActions,Mode::Quick});
        const bool walk=m_rooms.decorating() && !m_rooms.actionsOpen();
        m_ui.sync(m_rooms.modal(),{Layer::Room,m_rooms.controlMode(),walk,!walk});
        m_ui.sync(m_rooms.actionsOpen(),{Layer::RoomActions,Mode::Quick});
        m_ui.sync(overview(),{Layer::Map,Mode::Map});
        m_ui.sync(bool(m_quick),{Layer::Menu,Mode::Quick,false,true,true});
        m_ui.sync(m_help,{Layer::Help,Mode::Quick,false,true,true});
        auto& ctx=g_runtime_global_context;
        auto& window=*ctx.m_window_system;
        const bool blocked=!canMove();
        const bool cursor=m_ui.top().cursor;
        ctx.m_input_system->setGameplayBlocked(blocked);
        if (blocked) ctx.m_input_system->resetGameCommand();
        if (cursor && window.getFocusMode()) {m_restore_capture=true;window.setFocusMode(false);}
        else if (!cursor && m_restore_capture)
        {
            m_restore_capture=false;
            window.setFocusMode(true);
            ctx.m_input_system->resetGameCommand();
        }
        Controls::setMode(mode());
    }

    ActionContext GameRuntime::context() const
    {
        ActionContext ctx{m_selected,heldItem()};
        ctx.set(Tag::Busy,m_feature && !farmMenu() && m_feature->busy());
        const auto* demo=m_session?&m_session->demo():m_exploration.get();
        ctx.set(Tag::Seated,demo && demo->playerPosing());
        ctx.set(Tag::HasTarget,interaction()!=Target::None);
        ctx.set(Tag::Multiple,m_targets.size()>1);
        ctx.set(Tag::Trade,interaction()==Target::Shop && m_session && m_session->demo().story().shopOpen(m_selected.id));
        ctx.set(Tag::Inventory,m_feature && m_feature->hasInventory());
        ctx.set(Tag::UsableItem,m_feature && (!m_feature->hasTarget() || interaction()==Target::Plot) && m_feature->canUseHeld());
        ctx.set(Tag::Map,m_session || m_exploration || m_map);
        ctx.set(Tag::Navigate,m_session || m_exploration);
        ctx.set(Tag::Journal,bool(m_session));
        ctx.set(Tag::Save,m_session && m_session->hasSaves());
        ctx.set(Tag::Decorate,m_rooms.editable());
        ctx.set(Tag::Build,m_rooms.canBuild());
        return ctx;
    }

    static const char* contextPage(Target kind)
    {
        static constexpr const char* pages[]={"world","resident","furnishing","shop","plot","root"};
        return pages[size_t(kind)];
    }

    void GameRuntime::registerActions()
    {
        auto bind=[this](std::string name,Action action,std::optional<Tag> required,auto execute) {
            m_commands.emplace(std::move(name),action);
            m_actions.bind(action,{required,execute,{}});
        };
        auto room=[this](const ActionContext&,Controls::Request request){ return m_rooms.command(request); };
        auto story=[this](const ActionContext&,Controls::Request request){ return m_session->command(request); };
        auto feature=[this](const ActionContext&,Controls::Request request){ return m_feature->command(request); };
        bind("materials",Action::Materials,Tag::Decorate,room);
        bind("furniture",Action::Furniture,Tag::Decorate,room);
        bind("plan",Action::Plan,Tag::Build,room);
        bind("bag",Action::Inventory,Tag::Inventory,feature);
        m_commands.emplace("use",Action::UseHeld);
        m_actions.bind(Action::UseHeld,{Tag::UsableItem,feature,[](const ActionContext& ctx) {
            return !ctx.has(Tag::Seated) && ctx.held.kind!=HeldItem::Kind::None;
        }});
        bind("previousSlot",Action::PreviousSlot,Tag::Inventory,feature);
        bind("nextSlot",Action::NextSlot,Tag::Inventory,feature);
        bind("journal",Action::Journal,Tag::Journal,story);
        bind("save",Action::Save,Tag::Save,story);
        bind("load",Action::Load,Tag::Save,story);
        bind("resume",Action::Resume,Tag::Save,story);
        bind("map",Action::Map,Tag::Map,[this](const ActionContext&,Controls::Request request) {
            if (m_session) m_session->command(request);
            else if (m_exploration) m_exploration->toggleMap();
            else m_map->toggle();
            return true;
        });
        bind("guide",Action::Guide,Tag::Navigate,[this](const ActionContext&,Controls::Request) {
            (m_session?m_session->demo():*m_exploration).cycleDestination();
            return true;
        });
        bind("next",Action::CycleTarget,Tag::Multiple,[this](const ActionContext&,Controls::Request) {cycleTarget();return true;});
        bind("interact",Action::Interact,Tag::HasTarget,[this](const ActionContext&,Controls::Request) {return interact();});
        m_commands.emplace("talk",Action::Talk);
        m_actions.bind(Action::Talk,{Tag::HasTarget,[this](const auto&,auto){return interact();},
            [](const ActionContext& ctx){return ctx.target.kind==Target::Resident;}});
        m_commands.emplace("roomActions",Action::FurnitureActions);
        m_actions.bind(Action::FurnitureActions,{Tag::HasTarget,[this](const auto&,auto){return m_rooms.openTargetActions();},
            [](const ActionContext& ctx){return ctx.has(Tag::Decorate) && ctx.target.kind==Target::Furniture;}});
        bind("trade",Action::Trade,Tag::Trade,[this](const ActionContext&,Controls::Request) {return interact();});
        m_commands.emplace("work",Action::Interact);
        bind("menu",Action::Menu,{},[this](const ActionContext&,Controls::Request) {openMenu("root");return bool(m_quick);});
        bind("more",Action::More,{},[this](const ActionContext& ctx,Controls::Request) {
            openMenu(contextPage(ctx.target.kind));
            return bool(m_quick);
        });
    }

    void GameRuntime::run(Controls::Request request,std::optional<TargetRef> expected)
    {
        m_actions.submit(request,std::move(expected));
        m_actions.drain([this]{return context();});
    }


    void GameRuntime::dispatch(Controls::Request request)
    {
        if (request.action==Action::None) return;
        execute(request);
        syncFocus();
    }

    void GameRuntime::execute(Controls::Request request)
    {
        auto action=request.action;
        if (action==Action::ToggleHelp)
        {
            if (!m_help) m_helpMode=mode();
            m_help=!m_help;
            return;
        }
        switch (layer())
        {
        case Layer::Help:
            if (action==Action::Cancel) m_help=false;
            return;
        case Layer::Menu:
            if (action==Action::Local && request.key>=GLFW_KEY_1 && request.key<GLFW_KEY_1+int(m_quick->rows.size()))
            {
                m_quick->stack.back().selected=request.key-GLFW_KEY_1;
                action=Action::Confirm;
            }
            return quickKey(action);
        case Layer::RoomActions: case Layer::Room: m_rooms.command(request);return;
        case Layer::InventoryActions: case Layer::Inventory: m_feature->command(request);return;
        case Layer::Journal:
            if (action==Action::Menu && m_session->hasSaves()) return openMenu("files");
            m_session->command(request);return;
        case Layer::Story: return storyCommand(request);
        case Layer::Map:
            if (action==Action::Cancel || action==Action::Map) run({Action::Map});
            else if (action==Action::Guide) run(request);
            return;
        case Layer::World: break;
        case Layer::Count: return;
        }
        if (action==Action::Cancel && !ownsEscape()) return;
        if (m_feature && m_feature->busy())
        {
            if (action==Action::Cancel && m_feature->command(request)) m_actions.reset();
            else run(request);
            return;
        }
        if (action==Action::Sprint)
        {
            if (request.key<0 && g_runtime_global_context.m_window_system->getFocusMode()) m_pad_sprint=!m_pad_sprint;
            return;
        }
        if (action==Action::Local || action==Action::Restart || action==Action::Confirm)
        {
            if (m_feature && m_feature->command(request)) return;
            return storyCommand(request);
        }
        run(request);
    }

    void GameRuntime::storyCommand(Controls::Request request)
    {
        using Dialogue=StreetDemo::Action;
        if (m_session && m_session->command(request)) return;
        const int key=request.key;
        if (m_exploration && talking() && (key==GLFW_KEY_PAGE_UP || key==GLFW_KEY_PAGE_DOWN))
            m_exploration->scroll(key==GLFW_KEY_PAGE_UP?-1:1);
        if (request.action==Action::Cancel && talking())
            return queueAction((m_session?m_session->demo():*m_exploration).story().timeline().active()?Dialogue::Skip:Dialogue::Talk);
        if (request.action==Action::Talk) queueAction(Dialogue::Talk);
        if (key==GLFW_KEY_BACKSPACE) queueAction(Dialogue::Skip);
        if (key>=GLFW_KEY_1 && key<=GLFW_KEY_9) queueAction(Dialogue(int(Dialogue::First)+key-GLFW_KEY_1));
        if (request.action==Action::Confirm || request.action==Action::Interact) queueAction(Dialogue::Confirm);
        if (request.action==Action::Up) queueAction(Dialogue::Previous);
        if (request.action==Action::Down) queueAction(Dialogue::Next);
    }

    void GameRuntime::attach(PiccoloEngine& engine, std::filesystem::path saveDirectory)
    {
        Text::initialize();
        registerActions();
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
        // GLFW polls only with NavEnableGamepad. Reserve those events for the game,
        // not ImGui window navigation (notably the editor's focused dock or menu).
        ImGuiContextHook hook;
        hook.Type=ImGuiContextHookType_NewFramePre;
        hook.Callback=[](ImGuiContext* ctx,ImGuiContextHook*) {
            if (!g_is_editor_mode) ctx->IO.ConfigFlags&=~ImGuiConfigFlags_NavEnableGamepad;
        };
        ImGui::AddContextHook(ImGui::GetCurrentContext(),&hook);
        hook.Type=ImGuiContextHookType_NewFramePost;
        hook.UserData=this;
        hook.Callback=[](ImGuiContext* ctx,ImGuiContextHook* hook) {
            if (g_is_editor_mode) return;
            ctx->IO.ConfigFlags|=ImGuiConfigFlags_NavEnableGamepad;
            static_cast<GameRuntime*>(hook->UserData)->sampleInput();
        };
        ImGui::AddContextHook(ImGui::GetCurrentContext(),&hook);
        const auto& assets = *g_runtime_global_context.m_asset_manager;
        if (!m_light.load(assets.getFullPath("asset/ui/light.ui.json"))) LOG_ERROR("{}",m_light.error());
        if (!m_debug_ui.load(assets.getFullPath("asset/ui/debug.ui.json"))) LOG_ERROR("{}",m_debug_ui.error());
        if (!m_prompt.load(assets.getFullPath("asset/ui/prompt.ui.json"))) LOG_ERROR("{}",m_prompt.error());
        if (!m_quick_ui.load(assets.getFullPath("asset/ui/quick.ui.json"))) LOG_ERROR("{}",m_quick_ui.error());
        m_quick_ui.on("back",[this](int){ if (m_quick) m_quick->pending=Action::Cancel; });
        m_quick_ui.on("choose",[this](int i){
            if (m_quick && i>=0 && i<int(m_quick->rows.size()))
            {
                m_quick->stack.back().selected=i;
                m_quick->pending=Action::Confirm;
            }
        });
        g_runtime_global_context.m_window_system->registerOnKeyFunc([this](int key, int, int action, int) {
            if (!m_playing || g_is_editor_mode || action!=GLFW_PRESS || m_level.expired()) return;
            if (key==GLFW_KEY_E) g_runtime_global_context.m_input_system->consumeInteraction();
            if (ImGui::GetIO().WantTextInput || (!ownsEscape() && UIManager::capturesKeyboard())) return;
            dispatch(Controls::keyboard(mode(),key));
        });
        // Press runs after the host has checked Escape ownership. Only navigation repeats.
        g_runtime_global_context.m_input_system->registerOnKeyEvent([this](const KeyEvent& event) {
            if (event.phase!=KeyPhase::Repeat || !m_playing || g_is_editor_mode || m_level.expired() ||
                layer()==Layer::World || ImGui::GetIO().WantTextInput) return;
            const auto request=Controls::keyboard(mode(),event.key);
            if (request.action==Action::Up || request.action==Action::Down ||
                request.action==Action::Left || request.action==Action::Right ||
                (request.action==Action::Local && event.key>=GLFW_KEY_RIGHT && event.key<=GLFW_KEY_UP))
                dispatch(request);
        });
        g_runtime_global_context.m_window_system->registerOnScrollFunc([this](double, double delta) {
            if (m_feature && !g_is_editor_mode && !ownsEscape() && delta)
                dispatch(Controls::wheel(mode(),delta));
        });
        engine.setBeforeLevelTick([this, directory = std::move(saveDirectory)] {
            auto level = g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock();
            const bool playing = level && !g_is_editor_mode;
            if (level && m_level.lock() != level) m_appearance.bind(*level);
            if (m_playing != playing || m_level.lock() != level)
            {
                if (playing && !m_playing)
                {
                    const auto& assets=*g_runtime_global_context.m_asset_manager;
                    if (!Controls::loadBindings(assets.getFullPath("asset")))
                        LOG_ERROR("Missing or invalid asset/ui/input-bindings.json; keeping previous bindings");
                    Json config;
                    bool valid=assets.loadJson("asset/ui/quick-actions.json",config);
                    for (const auto* id:{"root","files","world","resident","shop","plot","furnishing"})
                        valid=valid && config[id].is_object();
                    for (const auto& [id,group]:config.object_items())
                    {
                        valid=valid && !group["title"].string_value().empty() && !group["items"].array_items().empty();
                        for (const auto& item:group["items"].array_items())
                            valid=valid && (m_commands.count(item.string_value()) || config[item.string_value()].is_object());
                    }
                    if (valid) m_menuConfig=std::move(config);
                    else LOG_ERROR("Invalid quick menu actions; keeping previous menu");
                }
                if (playing && m_restore_capture) g_runtime_global_context.m_window_system->setFocusMode(true);
                m_restore_capture=m_help=false;
                m_quick.reset();
                m_last_event.reset();
                m_ui.reset();
                m_actions.reset();
                m_targets.clear();
                m_selected={};
                m_manual=false;
                if (m_feature) m_feature->detach();
                m_feature=nullptr;
                if (!playing)
                {
                    m_registered.reset();
                    m_feature_url.clear();
                }
                if (!playing || m_session) m_state.reset();
                m_rooms.detach();
                m_session.reset();
                if (!playing) m_progress.clear();
                m_exploration.reset();
                m_map.reset();
                m_previewHour.reset();
                g_runtime_global_context.m_render_system->resetEnvironmentHour();
                m_action = StreetDemo::Action::None;
                g_runtime_global_context.m_input_system->setGameplayBlocked(false);
                m_level = level;
                if (!playing) m_pad_sprint = false;
                m_playing = playing;
                if (playing)
                {
                    const auto settings = StreetSettings::fromLevel(*level);
                    if (!settings.story_url.empty() && level->stringField("play_mode") == "exploration")
                    {
                        m_exploration = std::make_unique<StreetDemo>(*level,settings.story_url);
                        m_state = m_exploration->gameState();
                        if (m_state)
                        {
                            auto& previous = m_progress[settings.story_url];
                            std::string error;
                            if (previous && !m_state->restore(previous->snapshot(),error))
                            {
                                LOG_ERROR("{}",error);
                            }
                            previous = m_state;
                            if (m_feature_url!=settings.story_url)
                            {
                                m_feature_url=settings.story_url;
                                m_registered=createPlayFeature(m_feature_url,directory);
                            }
                            m_feature=m_registered.get();
                            if (m_feature) m_feature->bind(*level,*m_state);
                            if (m_rooms.bind(level,directory,roomPreview ? roomPreview() : nullptr)) m_rooms.attach(*m_exploration);
                        }
                    }
                    else if (!settings.story_url.empty())
                    {
                        const bool furnished = level->stringField("play_mode") != "story" &&
                                               m_rooms.bind(level,directory,roomPreview ? roomPreview() : nullptr);
                        m_session = std::make_unique<StorySession>(*level, settings.story_url, directory);
                        if (furnished) m_rooms.attach(m_session->demo());
                        m_state = m_session->demo().gameState();
                    }
                    else
                    {
                        auto name = std::filesystem::path(level->getLevelResUrl()).stem().stem().string();
                        const auto url = "asset/maps/" + name + ".minimap.json";
                        if (std::filesystem::exists(g_runtime_global_context.m_asset_manager->getFullPath(url)))
                            m_map.emplace().load(*level,url);
                    }
                }
                g_runtime_global_context.m_world_manager->bindGameState(m_state);
            }
        });
        engine.setAfterWorldTick([this](float dt) {
            auto level = m_level.lock();
            const bool playing = level && m_playing;
            m_delta_time = dt;
            if (playing) m_actions.drain([this]{return context();});
            if (level && m_ui.top().pause)
            {
                collectTargets(*level);
                syncFocus();
                return afterWorldTick(*level);
            }
            if (level && (!m_session || !m_session->modal()))
                m_appearance.update(*level, m_session ? m_session->demo().story().definition()["profiles"] : Json(), dt);
            if (playing)
            {
                if (m_session)
                {
                    auto& ctx = g_runtime_global_context;
                    const auto* window = ctx.m_window_system.get();
                    const bool active = (window->getFocusMode() || m_restore_capture) &&
                                        (window->hidden() || glfwGetWindowAttrib(window->getWindow(), GLFW_FOCUSED));
                    if (!m_rooms.modal()) m_session->tick(*level, active ? dt : 0.f, m_action);
                    m_rooms.tick(dt);
                    const auto& demo = m_session->demo();
                    if (demo.error().empty())
                    {
                        const auto& sky = demo.story().definition()["climate"][demo.story().weather()];
                        ctx.m_render_system->setEnvironmentHour(m_previewHour.value_or(float(demo.story().hourOfDay())),
                            sky["sunlight"].is_number() ? float(sky["sunlight"].number_value()) : 1.f,
                            sky["mist"].is_number() ? float(sky["mist"].number_value()) : 1.f);
                    }
                    m_action = StreetDemo::Action::None;
                }
                if (m_exploration)
                {
                    if (!farmMenu() && !m_rooms.modal()) m_exploration->tick(*level,dt,m_action);
                    if (m_feature)
                    {
                        const auto hour=m_previewHour.value_or(float(m_state->hourOfDay()));
                        g_runtime_global_context.m_render_system->setEnvironmentHour(hour);
                        m_feature->updateMusic(m_previewHour ? hour>=18.5f || hour<6.f : m_state->isNight(),dt);
                    }
                    m_rooms.tick(dt);
                    if (m_feature && !talking() && !m_rooms.modal() && !m_exploration->map().overview())
                        m_feature->tick(*level, std::clamp(dt,0.f,.1f));
                    m_action = StreetDemo::Action::None;
                }
                if (!m_session && !m_exploration && m_state && !m_state->timeline().active())
                    m_state->tick(std::clamp(dt,0.f,.1f));
                if (m_map)
                    if (auto player = level->getCurrentActiveCharacter().lock())
                        m_map->track(player->getPosition(),player->getRotation()*Vector3::NEGATIVE_UNIT_Y,{},false);
                collectTargets(*level);
                syncFocus();
                m_actions.update(m_feature && !farmMenu() && m_feature->busy());
                afterWorldTick(*level);
            }
        });
    }

    void GameRuntime::afterWorldTick(const Level& level)
    {
        const auto& pending = level.getInteractionEvents();
        if (pending.empty())
            return;
        if (m_listeners.empty())
        {
            m_last_event = pending.back();
            return;
        }
        // Reloading in a callback destroys the level's event storage. Finish this batch independently.
        const auto events = pending;
        for (const auto& event : events)
        {
            m_last_event = event;
            // Appending to a deque preserves references, but not iterators. New listeners start next event.
            const size_t count = m_listeners.size();
            for (size_t i = 0; i < count; ++i)
                m_listeners[i](event);
        }
        // A listener can replace the level before this frame's input and HUD pass.
        if (g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock().get()!=&level)
        {
            m_targets.clear();
            m_selected={};
            m_manual=false;
        }
    }

    void GameRuntime::sampleInput()
    {
        if (!m_playing || m_level.expired()) return;
        const auto& window=*g_runtime_global_context.m_window_system;
        const bool focused=window.hidden() || glfwGetWindowAttrib(window.getWindow(),GLFW_FOCUSED);
        const bool active=focused && (ImGui::GetIO().BackendFlags&ImGuiBackendFlags_HasGamepad);
        Controls::update(mode(),window.getFocusMode());
        if (m_quick && !m_help && m_quick->pending!=Action::None)
        {
            const Action pending=m_quick->pending;
            m_quick->pending=Action::None;
            dispatch({pending});
            return;
        }
        if (focused && window.getFocusMode() && !ownsEscape() && ImGui::IsMouseClicked(0)) dispatch(Controls::mouse(mode(),0));
        else if (focused && ImGui::IsMouseClicked(1) && layer()==Layer::Room && m_rooms.decorating()) dispatch(Controls::mouse(mode(),1));
        else if (focused && window.getFocusMode() && !ownsEscape() && ImGui::IsMouseClicked(1)) dispatch(Controls::mouse(mode(),1));
        else if (active) dispatch(Controls::gamepad(mode()));
        unsigned int movement=0;
        float yaw=0,pitch=0;
        if (active && window.getFocusMode() && canMove())
        {
            auto stick=[](ImGuiKey key){const float v=ImGui::GetKeyData(key)->AnalogValue;return v>Controls::analog().deadzone?v:0.f;};
            auto move=[&](ImGuiKey key,GameCommand cmd){if (stick(key)>0) movement|=unsigned(cmd);};
            move(ImGuiKey_GamepadLStickUp,GameCommand::forward);
            move(ImGuiKey_GamepadLStickDown,GameCommand::backward);
            move(ImGuiKey_GamepadLStickLeft,GameCommand::left);
            move(ImGuiKey_GamepadLStickRight,GameCommand::right);
            if (movement && m_pad_sprint && !m_rooms.decorating()) movement|=unsigned(GameCommand::sprint);
            const float turn=Controls::analog().turnSpeed*std::min(m_delta_time,.1f);
            yaw=turn*(stick(ImGuiKey_GamepadRStickLeft)-stick(ImGuiKey_GamepadRStickRight));
            pitch=turn*(stick(ImGuiKey_GamepadRStickDown)-stick(ImGuiKey_GamepadRStickUp));
        }
        g_runtime_global_context.m_input_system->setPadMotion(movement,yaw,pitch);
    }

    bool GameRuntime::drawOverlay(float x, float y, float w, float h)
    {
        if (m_level.expired()) return false;
        if (m_help)
        {
            const auto ctx=context();
            Controls::drawShortcuts(m_helpMode,m_help,x,y,w,h,[&](Action action,int key) {
                if (m_helpMode==Controls::Mode::Quick && action==Action::Local && m_quick)
                    return key-GLFW_KEY_1<int(m_quick->rows.size());
                if (farmMenu() && m_feature->actionsOpen() && action==Action::Local) return key-GLFW_KEY_1<m_feature->actionCount();
                if (m_rooms.actionsOpen() && action==Action::Local) return key-GLFW_KEY_1<int(m_rooms.actionIds().size());
                if (m_rooms.designing() && m_helpMode!=Controls::Mode::Quick)
                {
                    if (action==Action::Materials) return m_rooms.available(GLFW_KEY_H);
                    if (action==Action::Furniture) return m_rooms.available(GLFW_KEY_I);
                }
                if (m_rooms.designing() && m_helpMode!=Controls::Mode::Quick && (action==Action::Local || action==Action::Confirm))
                    return m_rooms.available(key);
                if (m_helpMode==Controls::Mode::Journal && action==Action::Menu) return m_session && m_session->hasSaves();
                if (m_helpMode!=Controls::Mode::World && m_helpMode!=Controls::Mode::Home) return true;
                if (ctx.has(Tag::Busy)) return action==Action::Cancel || action==Action::ToggleHelp;
                if (action==Action::Local) return ctx.has(Tag::Inventory);
                if (action==Action::Menu || action==Action::More)
                {
                    std::vector<Group> path;
                    return !rowsFor(action==Action::Menu?"root":contextPage(ctx.target.kind),ctx,path).empty();
                }
                if (action==Action::ToggleHelp || action==Action::Sprint) return true;
                return m_actions.canExecute(action,ctx)==ActionCheck::Allowed;
            });
            if (!m_help) syncFocus();
            return true;
        }
        if (m_quick) { drawQuick(x,y,w,h); return true; }
        if (m_playing && m_ui.top().hud && (m_session || m_exploration || m_map))
        {
            m_light.set("label",Text::get(m_rooms.editable()?"quick.home":"quick.open"));
            const bool inventory=m_feature && m_feature->hasInventory();
            m_light.set("anchor",inventory?"top-left":"bottom-left");
            m_light.set("offset",inventory?65:-12);
            m_light.draw({x,y},{w,h},false);
        }
        if (m_rooms.modal()) return m_rooms.draw(x,y,w,h);
        if (drawStory(x,y,w,h)) return true;
        if (overview()) return true;
        if (m_rooms.draw(x,y,w,h)) return true;
        const auto hint=interactionHint();
        if (hint.empty()) return false;
        m_prompt.set("prompt",hint);
        m_prompt.draw({x,y},{w,h},false);
        return true;
    }

    bool GameRuntime::drawStory(float x, float y, float w, float h)
    {
        if (m_exploration || m_map)
        {
            if (m_exploration) m_exploration->draw(x,y,w,h);
            else m_map->draw(x,y,w,h,0,{});
            if (talking()) return true;
            if (m_feature && !overview())
            {
                m_feature->setInteractionHint(interactionHint());
                m_feature->draw(x,y,w,h);
                return m_feature->hasInventory() || farmMenu();
            }
        }
        else if (m_session) m_session->draw(x,y,w,h);
        return m_session && m_session->modal();
    }

    void GameRuntime::drawDebugPanel() const
    {
        auto level = m_level.lock();
        if (!level || !m_debug) return;
        char stats[256];
        std::snprintf(stats, sizeof(stats), "%.1f FPS    %zu objects    %s", m_delta_time > 0 ? 1.f / m_delta_time : 0.f,
                      level->getAllGObjects().size(), level->getLevelResUrl().c_str());
        std::string report = stats;
        if (auto player = level->getCurrentActiveCharacter().lock())
        {
            const auto& p = player->getPosition();
            std::snprintf(stats, sizeof(stats), "\nPlayer    %.2f   %.2f   %.2f", p.x, p.y, p.z);
            report += stats;
        }
        if (m_last_event)
        {
            using Kind = InteractionEvent::Kind;
            report += m_last_event->kind == Kind::Opening ? "\nOpening  " :
                      m_last_event->kind == Kind::Closing ? "\nClosing  " : "\nInspect  ";
            report += m_last_event->target;
        }
        if (m_session) report += "\nStory    " + m_session->demo().state();
        m_debug_ui.set("report",report);
        m_debug_ui.draw({},GameCanvas::displaySize(),false);
    }
}
