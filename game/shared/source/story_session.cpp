#include "story_session.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/render/window_system.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace Narusaka
{
    using namespace Piccolo;

    StorySession::StorySession(const Level& level, const std::string& url, const std::filesystem::path& directory) :
        m_demo(level, url), m_url(url)
    {
        m_watch.bind(url);
        // Advance the same clock as the daytime game so appointments before night are not lost.
        if (StreetSettings::fromLevel(level).can_switch_layer && m_demo.error().empty())
        {
            auto& story = m_demo.story();
            const auto& opening = story.definition()["clock"]["night_hour"];
            if (opening.is_number())
                story.advance((opening.int_value()*60 - int(std::round(story.hourOfDay()*60)) + 1440) % 1440);
        }
        m_revision = m_demo.story().revision();
        if (!directory.empty() && !level.getLevelResUrl().empty() && m_demo.error().empty())
        {
            // Use the relative asset path so two districts with the same filename never share a slot.
            const auto& saveLevel = level.stringField("save_level");
            const auto key = std::filesystem::path(saveLevel.empty() ? level.getLevelResUrl() : saveLevel).lexically_normal();
            m_saves.emplace(directory / (key.has_root_path() || *key.begin() == ".." ? key.filename() : key));
            m_resume = m_saves->exists(0);
            m_slot_used = m_saves->exists(m_slot);
        }
    }

    void StorySession::message(std::string text)
    {
        m_notice = std::move(text);
        m_timeout = 4.f;
    }

    bool StorySession::key(int key)
    {
        if (key == GLFW_KEY_ESCAPE)
        {
            if (m_journal) key = GLFW_KEY_J;
            else if (m_shopping) key = GLFW_KEY_BACKSPACE;
        }
        if (m_resume)
        {
            if (key == GLFW_KEY_ENTER || key == GLFW_KEY_F8) m_request = Request::Resume;
            if (key == GLFW_KEY_N || key == GLFW_KEY_BACKSPACE) m_resume = false;
            return true;
        }
        if (m_shopping)
        {
            auto& story = m_demo.story();
            const auto& goods = story.definition()["shops"][m_shop]["stock"].object_items();
            const int count = int(goods.size());
            if (key == GLFW_KEY_B || key == GLFW_KEY_BACKSPACE)
                m_shopping = false;
            else if (count && (key == GLFW_KEY_DOWN || key == GLFW_KEY_UP))
                m_product = (m_product + (key == GLFW_KEY_UP ? -1 : 1) + count) % count;
            else if (count && key == GLFW_KEY_ENTER)
            {
                const auto& product = std::next(goods.begin(),m_product)->first;
                std::string error;
                if (story.buy(m_shop,product,error))
                {
                    m_pending = true;
                    m_shopping = !talking() && story.shopOpen(m_shop);
                    message("已购买：" + story.definition()["goods"][product]["label"].string_value());
                }
                else message(std::move(error));
            }
            return true;
        }
        if (key == GLFW_KEY_B && !m_journal && !talking() && !m_shop.empty())
        {
            if (!m_demo.story().shopOpen(m_shop)) message("尚未营业");
            else
            {
                m_product = 0;
                m_pauseWalkers = m_shopping = true;
            }
            return true;
        }
        if (key == GLFW_KEY_J)
        {
            m_journal = !m_journal;
            m_pauseWalkers = m_journal;
            m_page = 0;
            m_wheelOffset=-1;
            return true;
        }
        if (key == GLFW_KEY_PAGE_UP || key == GLFW_KEY_PAGE_DOWN)
        {
            int step = key == GLFW_KEY_PAGE_UP ? -1 : 1;
            if (m_journal) { m_page = std::max(0, m_page + step); m_wheelOffset=-1; }
            else if (talking()) m_demo.scroll(step);
            return true;
        }
        if (m_journal && key >= GLFW_KEY_1 && key <= GLFW_KEY_3)
        {
            m_slot = key - GLFW_KEY_0;
            m_slot_used = m_saves && m_saves->exists(m_slot);
            return true;
        }
        if (m_saves && (key == GLFW_KEY_F6 || key == GLFW_KEY_F9 || key == GLFW_KEY_F8))
        {
            m_request = key == GLFW_KEY_F6 ? Request::Save : key == GLFW_KEY_F9 ? Request::Load : Request::Resume;
            return true;
        }
        if (m_journal) return true;
        if (m_demo.story().timeline().active() && key != GLFW_KEY_BACKSPACE && key != GLFW_KEY_ESCAPE && key != GLFW_KEY_T && key != GLFW_KEY_ENTER)
            return true;
        if (key == GLFW_KEY_M && !talking()) m_demo.toggleMap();
        return false;
    }

    void StorySession::checkpoint(const Level& level)
    {
        if (!m_saves || !m_started || m_resume) return;
        const auto player = level.getCurrentActiveCharacter().lock();
        const auto object = player ? player->getObject().lock() : nullptr;
        const auto* motor = object ? object->tryGetComponent(MotorComponent) : nullptr;
        if (motor && !motor->isGrounded()) return;
        std::string result;
        if (!m_saves->save(0, m_url, m_demo.story(), level, result)) message(std::move(result));
        m_pending = false;
    }

    void StorySession::updateShop(const Level& level)
    {
        m_shop.clear();
        const auto& data = m_demo.story().definition();
        const auto player = level.getCurrentActiveCharacter().lock();
        if (!player) return;
        const auto scene = level.getPhysicsScene().lock();
        const InteractionView view {player->getPosition(), player->getRotation() * Vector3::NEGATIVE_UNIT_Y, scene.get()};
        float nearest = 1.5f * 1.5f;
        for (const auto& [id, shop] : data["shops"].object_items())
        {
            const auto& xyz = data["locations"][shop["location"].string_value()]["position"];
            const Vector3 point {float(xyz[0].number_value()),float(xyz[1].number_value()),float(xyz[2].number_value())};
            const float distance = (player->getPosition()-point).squaredLength();
            if (distance < nearest && view.canReach(point))
            {
                nearest = distance;
                m_shop = id;
            }
        }
    }

    void StorySession::reloadIfChanged(const Level& level)
    {
        m_poll = .75f;
        if (!m_watch.changed()) return;
        Json data;
        std::string error;
        m_watch.bind(m_url);
        if (!loadStoryAsset(m_url,data,error) || !m_demo.reload(level,std::move(data),error))
            message("更新失败，保留当前进度：" + error);
        else message("已更新世界数据");
    }

    void StorySession::tick(Level& level, float dt, StreetDemo::Action action)
    {
        m_timeout -= dt;
        if (!m_demo.error().empty()) return;
        const int product = std::exchange(m_clickedProduct,-1);
        if (m_shopping && product >= 0)
        {
            m_product = product;
            key(GLFW_KEY_ENTER);
        }
        const auto request = std::exchange(m_request, Request::None);
        if (request == Request::Load || request == Request::Resume)
        {
            std::string result;
            const int slot = request == Request::Load ? m_slot : 0;
            if (m_saves->load(slot, m_url, m_demo.story(), level, result))
            {
                m_demo.resetAfterLoad(level);
                m_revision = m_demo.story().revision();
                updateShop(level);
                m_resume = m_pending = m_journal = false;
                m_started = true;
                if (result.empty()) result = "已恢复进度";
            }
            message(std::move(result));
            return; // Discard the outgoing frame's input and interaction events.
        }
        if (m_resume) return;
        m_poll -= dt;
        if (!modal() && m_poll <= 0.f) reloadIfChanged(level);
        if (m_journal || m_shopping)
        {
            // No resident movement while reading; stop the last walk cycle and its footstep events too.
            if (m_pauseWalkers) m_demo.stopWalkers();
            m_demo.holdCamera();
            m_pauseWalkers = false;
        }
        else
        {
            m_demo.tick(level, dt, action);
            updateShop(level);
            // Interaction scripts run before this tick, so compare against the previous frame.
            if (m_revision != m_demo.story().revision())
            {
                m_revision = m_demo.story().revision();
                m_pending = true;
            }
            m_started = true;
        }
        if (request == Request::Save)
        {
            std::string result;
            if (m_saves->save(m_slot, m_url, m_demo.story(), level, result))
            {
                m_slot_used = true;
                message("已保存到位置 " + std::to_string(m_slot));
            }
            else message(std::move(result));
        }
        if (m_pending && m_saves) checkpoint(level);
    }
}
