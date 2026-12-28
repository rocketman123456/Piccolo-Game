#include "management_feature.h"
#include "farm.h"
#include "play_feature.h"
#include "shrine_music.h"
#include "runtime/function/story/story.h"

namespace Narusaka
{
    namespace
    {
        class KitayamaFeature final : public PlayFeature
        {
        public:
            explicit KitayamaFeature(const std::filesystem::path& directory) : farm(directory) {}

            void bind(Piccolo::Level& level, Piccolo::StoryRuntime& story) override { farm.bind(level, story); }
            void detach() override { farm.detach(); }
            bool save() const override { return farm.save(); }
            bool command(Controls::Request request) override { return farm.command(request); }
            bool actionsOpen() const override { return farm.actionsOpen(); }
            int actionCount() const override { return farm.actionCount(); }
            bool wantsCursor() const override { return farm.wantsCursor(); }
            bool modal() const override { return farm.modal(); }
            bool busy() const override { return farm.busy(); }
            bool hasTarget() const override { return farm.hasTarget(); }
            bool hasInventory() const override { return true; }
            bool canUseHeld() const override { return farm.canUseHeld(); }
            const std::string& targetHint() const override { return farm.targetHint(); }
            HeldItem heldItem() const override { return farm.heldItem(); }
            std::string targetId() const override { return farm.targetId(); }
            Piccolo::Vector3 targetPosition() const override { return farm.targetPosition(); }
            void setInteractionHint(const std::string& text) override { farm.setInteractionHint(text); }
            void tick(Piccolo::Level& level, float dt) override { farm.tick(level, dt); }
            void updateMusic(bool, float) override {}
            void draw(float x, float y, float w, float h) override { farm.draw(x, y, w, h); }

        private:
            Farm farm;
        };

        // Day/night shrine ambience. Registered on its own so it can be dropped or swapped
        // without touching the farming slice.
        class ShrineMusicFeature final : public PlayFeature
        {
        public:
            void bind(Piccolo::Level& level, Piccolo::StoryRuntime& story) override { music.bind(level, story.isNight()); }
            void detach() override { music = {}; }
            bool save() const override { return true; }
            bool command(Controls::Request) override { return false; }
            bool actionsOpen() const override { return false; }
            int actionCount() const override { return 0; }
            bool wantsCursor() const override { return false; }
            bool modal() const override { return false; }
            bool busy() const override { return false; }
            bool hasTarget() const override { return false; }
            bool hasInventory() const override { return false; }
            bool canUseHeld() const override { return false; }
            const std::string& targetHint() const override { return hint; }
            HeldItem heldItem() const override { return {}; }
            std::string targetId() const override { return {}; }
            Piccolo::Vector3 targetPosition() const override { return {}; }
            void setInteractionHint(const std::string&) override {}
            void tick(Piccolo::Level&, float) override {}
            void updateMusic(bool night, float dt) override { music.tick(night, dt); }
            void draw(float, float, float, float) override {}

        private:
            ShrineMusic music;
            const std::string hint;
        };
    }

    void registerManagementFeature()
    {
        const std::string url = "asset/scripts/kitayama_story.json";
        registerPlayFeature(url, [](const std::filesystem::path& directory) -> std::unique_ptr<PlayFeature> {
            return std::make_unique<KitayamaFeature>(directory);
        });
        registerPlayFeature(url, [](const std::filesystem::path&) -> std::unique_ptr<PlayFeature> {
            return std::make_unique<ShrineMusicFeature>();
        });
    }
}
