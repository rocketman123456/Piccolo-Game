#include "game_runtime.h"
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
        if (auto level = m_level.lock(); m_session && level)
            m_session->checkpoint(*level);
    }

    void GameRuntime::attach(PiccoloEngine& engine, std::filesystem::path saveDirectory)
    {
        g_runtime_global_context.m_window_system->registerOnKeyFunc([this](int key, int, int action, int) {
            if (key == GLFW_KEY_F3 && action == GLFW_PRESS)
                m_debug = !m_debug;
            if (action == GLFW_PRESS && !g_is_editor_mode && (m_session || m_exploration || m_map))
            {
                using Action = StreetDemo::Action;
                const auto dialogueKey = [&] {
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
        });
        engine.setBeforeLevelTick([this, directory = std::move(saveDirectory)] {
            auto level = g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock();
            const bool playing = level && !g_is_editor_mode;
            if (level && m_level.lock() != level) m_appearance.bind(*level);
            if (m_playing != playing || m_level.lock() != level)
            {
                m_last_event.reset();
                if (!playing || m_session) m_state.reset();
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
                        }
                    }
                    else if (!settings.story_url.empty())
                    {
                        m_session = std::make_unique<StorySession>(*level, settings.story_url, directory);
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
                    const bool active = window->getFocusMode() && (window->hidden() || glfwGetWindowAttrib(window->getWindow(), GLFW_FOCUSED));
                    m_session->tick(*level, active ? dt : 0.f, m_action);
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
                    ctx.m_input_system->setDialogueActive(m_session->modal());
                }
                if (m_exploration)
                {
                    m_exploration->tick(*level,dt,m_action);
                    m_action = StreetDemo::Action::None;
                    g_runtime_global_context.m_input_system->setDialogueActive(talking());
                }
                if (!m_session && !m_exploration && m_state && !m_state->timeline().active())
                    m_state->tick(std::clamp(dt,0.f,.1f));
                if (m_map)
                    if (auto player = level->getCurrentActiveCharacter().lock())
                        m_map->track(player->getPosition(),player->getRotation()*Vector3::NEGATIVE_UNIT_Y,{},false);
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
    }

    bool GameRuntime::drawStory(float x, float y, float w, float h) const
    {
        if (m_exploration || m_map)
        {
            GameCanvas canvas;
            if (m_exploration) m_exploration->draw(x,y,w,h);
            else m_map->draw(canvas,x,y,w,h,0,{});
            if (talking()) return true;
            if (!m_preset && w >= 320 && h >= 260)
            {
                const Vector2 p{x+18,y+h-40};
                canvas.fill(p,p+Vector2(136,28),rgba(17,26,34,210),5);
                canvas.text(p+7,rgba(255,224,162),"[ ]  切换光照时刻",0,14);
            }
        }
        else if (!m_session) return false;
        else if (!m_preset) m_session->draw(x,y,w,h);
        if (m_preview_hour && w >= 240 && h >= 150)
        {
            GameCanvas canvas;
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
            const Vector2 origin {x+18,y+h-40};
            canvas.fill(origin,origin+canvas.measure(label,0,14)+14,rgba(17,26,34,225),5);
            canvas.text(origin+7,rgba(255,224,162),label,0,14);
        }
        return m_session && m_session->modal();
    }

    void GameRuntime::drawDebugPanel() const
    {
        auto level = m_level.lock();
        if (!level || !m_debug) return;
        GameCanvas canvas;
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
        const Vector2 p {20, 110};
        canvas.fill(p, p + canvas.measure(report) + 20, rgba(17, 26, 34, 225), 6);
        canvas.text(p + 10, rgba(230, 245, 242), report);
    }
}
