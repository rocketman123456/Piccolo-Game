#pragma once
#include "street_demo.h"
#include "game_controls.h"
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
        bool command(Controls::Request request);
        const auto& targets() const { return m_shops.targets(); }
        bool selectTarget(std::string_view id) { return !m_shopping && m_shops.selectTarget(id); }
        void tick(Piccolo::Level& level, float dt, StreetDemo::Action action);
        void draw(float x, float y, float width, float height) const;
        bool modal() const { return m_resume || m_journal || m_shopping || m_demo.talking(); }
        bool talking() const { return m_demo.talking(); }
        bool journal() const { return m_journal; }
        bool hasSaves() const { return bool(m_saves); }
        const std::string& shop() const { return m_shops.id(); }
        const Piccolo::Vector3& shopPosition() const { return m_shops.position(); }
        bool openShop();
        StreetDemo& demo() { return m_demo; }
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
        NearbyTargets m_shops;
        int m_product {};
        mutable int m_clickedProduct {-1};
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
        mutable int m_wheelOffset=-1,m_wheelPage=-1;
        mutable std::uint64_t m_bookVersion=~std::uint64_t{},m_shopVersion=~std::uint64_t{};
        mutable std::string m_entries,m_stockShop;
        mutable int m_stockProduct=-1,m_stockRows=0;
        mutable Json m_stockRowsData;
        std::string m_notice;
        float m_timeout {};
    };
}
