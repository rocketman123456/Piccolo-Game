#include "game_runtime.h"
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

    namespace
    {
        struct Daylight { const char* name; int hour, minute; };
        constexpr std::array<Daylight,8> periods {{
            {"清晨",6,15}, {"上午",9,30}, {"午休",12,15}, {"下午",14,30},
            {"放学后",16,50}, {"黄昏",18,15}, {"夜晚",20,0}, {"深夜",23,30}
        }};
    }

    void GameRuntime::checkpoint()
    {
        if (m_farming && !m_farm->save()) LOG_ERROR("无法保存北山进度");
        if (auto level = m_level.lock(); m_session && level)
            m_session->checkpoint(*level);
    }

    bool GameRuntime::overview() const
    {
        if (m_session) return m_session->demo().map().overview();
        return m_exploration ? m_exploration->map().overview() : m_map && m_map->overview();
    }

    bool GameRuntime::available(Target target) const
    {
        switch (target)
        {
            case Target::World:
                if (auto level=m_level.lock()) return !level->getInteractionPrompt().empty();
                return false;
            case Target::Resident:
                return m_session ? !m_session->demo().nearby().empty() : m_exploration && !m_exploration->nearby().empty();
            case Target::Furniture: return m_rooms.hasTarget();
            case Target::Shop: return m_session && !m_session->shop().empty();
            case Target::Plot: return m_farming && m_farm->hasTarget();
            default: return false;
        }
    }

    GameRuntime::Target GameRuntime::nextTarget(Target from) const
    {
        const int count=int(Target::None);
        const int first=from==Target::None ? 0 : int(from)+1;
        for (int i=0; i<count; ++i)
        {
            const auto candidate=Target((first+i)%count);
            if (available(candidate)) return candidate;
        }
        return Target::None;
    }

    GameRuntime::Target GameRuntime::interaction() const
    {
        return available(m_selected) ? m_selected : nextTarget(Target::None);
    }

    std::string GameRuntime::interactionHint() const
    {
        const auto target=interaction();
        std::string hint;
        const auto* demo=m_session ? &m_session->demo() : m_exploration.get();
        if (target==Target::World)
        {
            hint=m_level.lock()->getInteractionPrompt();
            if (hint.rfind("[E]",0)!=0) hint="[E] "+hint;
        }
        if (target==Target::Resident)
        {
            const auto& id=demo->nearby();
            const auto& data=demo->story().definition();
            const auto& profile=data["profiles"][id]["label"].string_value();
            const auto& name=profile.empty() ? data["residents"][id]["label"].string_value() : profile;
            hint="[E] 交谈 · "+(name.empty() ? id : name);
        }
        if (target==Target::Shop)
        {
            const auto& shop=demo->story().definition()["shops"][m_session->shop()];
            hint="[E] 购物 · "+shop["label"].string_value();
            if (!demo->story().shopOpen(m_session->shop()))
                hint+="  "+shop["open"].string_value()+" - "+shop["close"].string_value();
        }
        if (target==Target::Furniture) hint=m_rooms.targetHint();
        if (target==Target::Plot) hint=m_farm->plotHint();
        if (target!=Target::None && (nextTarget(target)!=target || m_rooms.multipleTargets())) hint+="   [Tab] 切换";
        if (m_rooms.canBuild()) hint+="   [K] 逐格建造";
        if (m_rooms.editable()) hint+="   [H] 建材背包   [I] 家具背包";
        return hint;
    }

    void GameRuntime::handleKey(int key, int action)
    {
        if (!g_is_editor_mode && action==GLFW_PRESS && !m_rooms.modal() && !farmMenu())
        {
            auto& input=*g_runtime_global_context.m_input_system;
            if (talking() || (m_session && m_session->modal()))
            {
                if (key==GLFW_KEY_E) { input.consumeInteraction(); key=GLFW_KEY_ENTER; }
            }
            else if (overview())
            {
                if (key==GLFW_KEY_ESCAPE) key=GLFW_KEY_M;
                if (key==GLFW_KEY_H || key==GLFW_KEY_I || key==GLFW_KEY_K || key==GLFW_KEY_TAB) return;
                if (key==GLFW_KEY_E) { input.consumeInteraction(); return; }
            }
            else if (key==GLFW_KEY_B && m_rooms.editable() && !available(Target::Shop)) key=GLFW_KEY_I;
            else if (!UIManager::capturesKeyboard() && (key==GLFW_KEY_E || key==GLFW_KEY_TAB))
            {
                const auto target=interaction();
                if (key==GLFW_KEY_TAB)
                {
                    if (target!=Target::Furniture || !m_rooms.cycleTarget()) m_selected=nextTarget(target);
                    return;
                }
                if (target==Target::World || target==Target::None) return;
                input.consumeInteraction(); // The level must not also activate a door or script.
                if (target==Target::Resident) key=GLFW_KEY_T;
                if (target==Target::Shop) key=GLFW_KEY_B;
            }
        }
        if (!g_is_editor_mode && ((m_session && !m_session->modal()) ||
            (m_farming && !talking() && !m_farm->busy())) && action == GLFW_PRESS &&
            (m_rooms.modal() || !Piccolo::UIManager::capturesKeyboard()) && m_rooms.key(key))
        {
            m_action = StreetDemo::Action::None;
            auto& input = *g_runtime_global_context.m_input_system;
            if (m_rooms.decorating()) input.consumeInteraction();
            else input.resetGameCommand();
            input.setDialogueActive(m_rooms.modal() && !m_rooms.decorating());
            return;
        }
        if (action != GLFW_RELEASE && Piccolo::UIManager::capturesKeyboard()) return;
        if (key == GLFW_KEY_F3 && action == GLFW_PRESS)
            m_debug = !m_debug;
        if (action == GLFW_PRESS && !g_is_editor_mode && (m_session || m_exploration || m_map))
        {
            using Action = StreetDemo::Action;
            if (m_farming && !talking() && !m_exploration->map().overview() && m_farm->key(key))
            {
                m_action = Action::None;
                g_runtime_global_context.m_input_system->setDialogueActive(m_farm->busy());
                return;
            }
            const auto dialogueKey = [&] {
                if (key==GLFW_KEY_ESCAPE && talking())
                {
                    const auto& demo=m_session ? m_session->demo() : *m_exploration;
                    key=demo.story().timeline().active() ? GLFW_KEY_BACKSPACE : GLFW_KEY_T;
                }
                if (key == GLFW_KEY_T) queueAction(Action::Talk);
                if (key == GLFW_KEY_BACKSPACE) queueAction(Action::Skip);
                if (key >= GLFW_KEY_1 && key <= GLFW_KEY_9)
                    queueAction(Action(int(Action::First) + key - GLFW_KEY_1));
                if (key == GLFW_KEY_ENTER) queueAction(Action::Confirm);
                if (key == GLFW_KEY_UP) queueAction(Action::Previous);
                if (key == GLFW_KEY_DOWN) queueAction(Action::Next);
            };
            if ((key == GLFW_KEY_LEFT_BRACKET || key == GLFW_KEY_RIGHT_BRACKET) && !talking() && (!m_session || !m_session->modal()))
            {
                const bool next = key == GLFW_KEY_RIGHT_BRACKET;
                const size_t count = periods.size();
                const size_t index = m_preset.value_or(next ? count-1 : 0);
                m_preset = (index + (next ? 1 : count-1)) % count;
                const auto& period = periods[*m_preset];
                m_preview_hour = period.hour + period.minute/60.f;
                if (!m_session) g_runtime_global_context.m_render_system->setEnvironmentHour(*m_preview_hour);
                return;
            }
            if (!m_session)
            {
                if (m_exploration) dialogueKey();
                if (talking()) return;
                if (key == GLFW_KEY_M) m_exploration ? m_exploration->toggleMap() : m_map->toggle();
                if (key == GLFW_KEY_N && m_exploration) m_exploration->cycleDestination();
                if (key == GLFW_KEY_F4)
                {
                    m_preset.reset();
                    m_preview_hour.reset();
                    g_runtime_global_context.m_render_system->resetEnvironmentHour();
                }
                return;
            }
            if (key == GLFW_KEY_F4 && !m_session->modal())
            {
                if (m_preview_hour) m_preview_hour.reset();
                else m_preview_hour = static_cast<float>(m_session->demo().story().hourOfDay());
                m_preset.reset();
                return;
            }
            if (key == GLFW_KEY_M && m_preset)
            {
                m_preset.reset();
                m_preview_hour.reset();
            }
            if (m_session->key(key))
            {
                m_action = Action::None;
                g_runtime_global_context.m_input_system->setDialogueActive(m_session->modal());
                return;
            }
            dialogueKey();
            if (talking()) return;
        }
        if (key == GLFW_KEY_L && action == GLFW_PRESS && !g_is_editor_mode)
            if (auto level = m_level.lock(); level && m_can_switch_layer)
                level->setAlternateLayer(!level->isAlternateLayer());
    }

    void GameRuntime::attach(PiccoloEngine& engine, std::filesystem::path saveDirectory)
    {
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
        const auto& assets = *g_runtime_global_context.m_asset_manager;
        if (!m_light.load(assets.getFullPath("asset/ui/light.ui.json"))) LOG_ERROR("{}",m_light.error());
        if (!m_debug_ui.load(assets.getFullPath("asset/ui/debug.ui.json"))) LOG_ERROR("{}",m_debug_ui.error());
        if (!m_prompt.load(assets.getFullPath("asset/ui/prompt.ui.json"))) LOG_ERROR("{}",m_prompt.error());
        g_runtime_global_context.m_window_system->registerOnKeyFunc([this](int key, int, int action, int) {
            handleKey(key,action);
        });
        g_runtime_global_context.m_window_system->registerOnScrollFunc([this](double, double delta) {
            if (m_farming && !g_is_editor_mode && !talking() && !m_exploration->map().overview())
                m_farm->scroll(delta);
        });
        engine.setBeforeLevelTick([this, directory = std::move(saveDirectory)] {
            auto level = g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock();
            const bool playing = level && !g_is_editor_mode;
            if (level && m_level.lock() != level) m_appearance.bind(*level);
            if (m_playing != playing || m_level.lock() != level)
            {
                m_last_event.reset();
                m_selected = Target::None;
                if (m_farming) m_farm->detach();
                m_farming = false;
                m_shrineMusic = {};
                if (!playing) m_farm.reset();
                if (!playing || m_session) m_state.reset();
                m_rooms.detach();
                m_session.reset();
                if (!playing) m_progress.clear();
                m_exploration.reset();
                m_map.reset();
                m_preview_hour.reset();
                m_preset.reset();
                g_runtime_global_context.m_render_system->resetEnvironmentHour();
                m_action = StreetDemo::Action::None;
                g_runtime_global_context.m_input_system->setDialogueActive(false);
                m_level = level;
                m_playing = playing;
                m_can_switch_layer = false;
                if (playing)
                {
                    const auto settings = StreetSettings::fromLevel(*level);
                    m_can_switch_layer = settings.can_switch_layer;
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
                            if (settings.story_url == "asset/scripts/kitayama_story.json")
                            {
                                if (!m_farm) m_farm = std::make_unique<Farm>(directory);
                                m_farm->bind(*level,*m_state);
                                m_farming = true;
                                if (m_rooms.bind(level,directory,roomPreview ? roomPreview() : nullptr))
                                    m_rooms.attach(*m_exploration);
                                m_shrineMusic.bind(*level, m_state->isNight());
                            }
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
                    if (m_session->modal())
                    {
                        m_preview_hour.reset();
                        m_preset.reset();
                    }
                    if (m_preview_hour && !m_preset && active)
                        *m_preview_hour = std::fmod(*m_preview_hour + dt * .5f, 24.f);
                    if (demo.error().empty())
                    {
                        const auto& sky = demo.story().definition()["climate"][demo.story().weather()];
                        ctx.m_render_system->setEnvironmentHour(m_preview_hour ? *m_preview_hour :
                                                               static_cast<float>(demo.story().hourOfDay()),
                            sky["sunlight"].is_number() ? float(sky["sunlight"].number_value()) : 1.f,
                            sky["mist"].is_number() ? float(sky["mist"].number_value()) : 1.f);
                    }
                    m_action = StreetDemo::Action::None;
                    ctx.m_input_system->setDialogueActive(m_session->modal() || (m_rooms.modal() && !m_rooms.decorating()));
                }
                if (m_exploration)
                {
                    if (!farmMenu() && !m_rooms.modal()) m_exploration->tick(*level,dt,m_action);
                    if (m_farming)
                    {
                        if (!m_preview_hour)
                            g_runtime_global_context.m_render_system->setEnvironmentHour(float(m_state->hourOfDay()));
                        const bool night = m_preview_hour ? *m_preview_hour >= 18.5f || *m_preview_hour < 6.f : m_state->isNight();
                        m_shrineMusic.tick(night, dt);
                        m_rooms.tick(dt);
                    }
                    if (m_farming && !talking() && !m_rooms.modal() && !m_exploration->map().overview())
                        m_farm->tick(*level, std::clamp(dt,0.f,.1f));
                    m_action = StreetDemo::Action::None;
                    g_runtime_global_context.m_input_system->setDialogueActive(talking() || (m_farming && m_farm->busy()) ||
                                                                              (m_rooms.modal() && !m_rooms.decorating()));
                }
                if (!m_session && !m_exploration && m_state && !m_state->timeline().active())
                    m_state->tick(std::clamp(dt,0.f,.1f));
                if (m_map)
                    if (auto player = level->getCurrentActiveCharacter().lock())
                        m_map->track(player->getPosition(),player->getRotation()*Vector3::NEGATIVE_UNIT_Y,{},false);
                if (!available(m_selected)) m_selected=Target::None;
                afterWorldTick(*level);
            }
            auto& window = *g_runtime_global_context.m_window_system;
            const bool modal = playing && ((m_rooms.modal() && !m_rooms.decorating()) || (m_session ? m_session->modal() : talking()));
            if (modal && window.getFocusMode())
            {
                m_restore_capture = true;
                window.setFocusMode(false);
            }
            else if (!modal && m_restore_capture)
            {
                m_restore_capture = false;
                if (playing && !farmMenu()) window.setFocusMode(true);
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
    }

    bool GameRuntime::drawOverlay(float x, float y, float w, float h)
    {
        auto button = [&](ImGuiKey pad, int key) {
            if (ImGui::IsKeyPressed(pad,false)) handleKey(key,GLFW_PRESS);
        };
        button(ImGuiKey_GamepadDpadUp,GLFW_KEY_UP);
        button(ImGuiKey_GamepadDpadDown,GLFW_KEY_DOWN);
        button(ImGuiKey_GamepadDpadLeft,m_rooms.modal()?GLFW_KEY_LEFT:GLFW_KEY_PAGE_UP);
        button(ImGuiKey_GamepadDpadRight,m_rooms.modal()?GLFW_KEY_RIGHT:GLFW_KEY_PAGE_DOWN);
        const bool design=m_rooms.designing();
        const bool bags=design || (!ownsEscape() && m_rooms.editable());
        button(ImGuiKey_GamepadR1,design?(m_rooms.decorating()?GLFW_KEY_F:GLFW_KEY_PAGE_DOWN):GLFW_KEY_TAB);
        if (design)
        {
            button(ImGuiKey_GamepadL1,m_rooms.decorating()?GLFW_KEY_V:GLFW_KEY_PAGE_UP);
            button(ImGuiKey_GamepadStart,GLFW_KEY_ENTER);
            button(ImGuiKey_GamepadR2,GLFW_KEY_Y);
            button(ImGuiKey_GamepadL3,GLFW_KEY_X);
            button(ImGuiKey_GamepadR3,GLFW_KEY_TAB);
        }
        if (bags) button(ImGuiKey_GamepadL2,GLFW_KEY_I);
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown,false))
        {
            if (!ownsEscape() && interaction()==Target::World)
                g_runtime_global_context.m_input_system->onKey(GLFW_KEY_E,0,GLFW_PRESS,0);
            handleKey(GLFW_KEY_E,GLFW_PRESS);
        }
        button(ImGuiKey_GamepadFaceRight,GLFW_KEY_ESCAPE);
        button(ImGuiKey_GamepadFaceLeft,bags && (design || !available(Target::Shop))?GLFW_KEY_H:GLFW_KEY_B);
        button(ImGuiKey_GamepadFaceUp,design?GLFW_KEY_R:GLFW_KEY_J);
        button(ImGuiKey_GamepadBack,design?GLFW_KEY_Z:GLFW_KEY_M);
        unsigned int movement=0;
        float yaw=0,pitch=0;
        if (m_rooms.decorating())
        {
            auto stick=[](ImGuiKey key){return ImGui::GetKeyData(key)->AnalogValue;};
            auto move=[&](ImGuiKey key,GameCommand cmd){if (stick(key)>.25f) movement|=unsigned(cmd);};
            move(ImGuiKey_GamepadLStickUp,GameCommand::forward);
            move(ImGuiKey_GamepadLStickDown,GameCommand::backward);
            move(ImGuiKey_GamepadLStickLeft,GameCommand::left);
            move(ImGuiKey_GamepadLStickRight,GameCommand::right);
            const float turn=2.2f*ImGui::GetIO().DeltaTime;
            yaw=turn*(stick(ImGuiKey_GamepadRStickLeft)-stick(ImGuiKey_GamepadRStickRight));
            pitch=turn*(stick(ImGuiKey_GamepadRStickDown)-stick(ImGuiKey_GamepadRStickUp));
        }
        g_runtime_global_context.m_input_system->setPadMotion(movement,yaw,pitch);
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
            if (m_farming && !m_exploration->map().overview())
            {
                m_farm->setInteractionHint(interactionHint());
                m_farm->draw(x,y,w,h);
                if (!m_preset || farmMenu()) return true;
            }
            if (!m_preset && w >= 320 && h >= 260)
            {
                m_light.set("label","[ ]  切换光照时刻");
                m_light.set("anchor","bottom-left");
                m_light.set("offset",-12);
                m_light.draw({x,y},{w,h},false);
            }
        }
        else if (!m_session) return false;
        else if (!m_preset) m_session->draw(x,y,w,h);
        if (m_preview_hour && w >= 240 && h >= 150)
        {
            char label[96];
            if (m_preset)
            {
                const auto& period = periods[*m_preset];
                std::snprintf(label, sizeof(label), "%s  %02d:%02d    [ ] 切换    F4 返回",
                              period.name, period.hour, period.minute);
            }
            else
            {
                const int minute = int(*m_preview_hour * 60);
                std::snprintf(label, sizeof(label), "[F4] 光照预览  %02d:%02d", minute/60, minute%60);
            }
            m_light.set("label",label);
            m_light.set("anchor",m_farming ? "top-left" : "bottom-left");
            m_light.set("offset",m_farming ? 65 : -12);
            m_light.draw({x,y},{w,h},false);
        }
        return m_farming || (m_session && m_session->modal());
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
