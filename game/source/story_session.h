#pragma once
#include "street_demo.h"
#include "runtime/function/story/story_saves.h"
#include "runtime/function/story/story_asset.h"
#include <filesystem>
#include <optional>

namespace Narusaka
{
    // Owns one play session. Editor playtests deliberately have no on-disk slots.
    class StorySession
    {
    public:
        StorySession(const Piccolo::Level& level, const std::string& url, const std::filesystem::path& directory);
        bool key(int key);
        void tick(Piccolo::Level& level, float dt, StreetDemo::Action action);
        void draw(float x, float y, float width, float height) const;
        bool modal() const { return m_resume || m_journal || m_shopping || m_demo.talking(); }
        bool talking() const { return m_demo.talking(); }
        const StreetDemo& demo() const { return m_demo; }
        void checkpoint(const Piccolo::Level& level);

    private:
        enum class Request { None, Save, Load, Resume };
        void message(std::string text);
        void drawJournal(float x, float y, float width, float height) const;
        void drawShop(float x, float y, float width, float height) const;
        void updateShop(const Piccolo::Level& level);
        void reloadIfChanged(const Piccolo::Level& level);
        Piccolo::StoryWatch m_watch;
        float m_poll {};
        std::string m_shop;
        int m_product {};
        bool m_shopping {};
        StreetDemo m_demo;
        std::uint64_t m_revision {};
        std::string m_url;
        std::optional<Piccolo::StorySaves> m_saves;
        Request m_request {};
        bool m_resume {}, m_journal {}, m_pauseWalkers {}, m_pending {}, m_started {};
        int m_slot {1};
        bool m_slot_used {};
        mutable int m_page {};
        std::string m_notice;
        float m_timeout {};
    };
}
