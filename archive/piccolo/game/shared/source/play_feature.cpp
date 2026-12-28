#include "play_feature.h"
#include <utility>

namespace Narusaka
{
    namespace
    {
        std::map<std::string, std::vector<PlayFeatureFactory>> factories;

        // Aggregates every slice registered for one URL. Input goes to the first slice that
        // consumes it; lifecycle calls fan out to all of them (detach in reverse order).
        class CompositePlayFeature final : public PlayFeature
        {
        public:
            void add(std::unique_ptr<PlayFeature> feature) { parts.push_back(std::move(feature)); }

            void bind(Piccolo::Level& level, Piccolo::StoryRuntime& story) override
            { for (auto& part : parts) part->bind(level, story); }
            void detach() override
            { for (auto it = parts.rbegin(); it != parts.rend(); ++it) (*it)->detach(); }
            bool save() const override
            {
                bool ok = true;
                for (const auto& part : parts) ok = part->save() && ok;
                return ok;
            }
            bool command(Controls::Request request) override
            {
                for (const auto& part : parts) if (part->command(request)) return true;
                return false;
            }
            int actionCount() const override
            {
                for (const auto& part:parts) if (part->actionsOpen()) return part->actionCount();
                return 0;
            }
            bool actionsOpen() const override { return any([](const auto& p) { return p->actionsOpen(); }); }
            bool wantsCursor() const override { return any([](const auto& p) { return p->wantsCursor(); }); }
            bool modal() const override { return any([](const auto& p) { return p->modal(); }); }
            bool busy() const override { return any([](const auto& p) { return p->busy(); }); }
            bool hasTarget() const override { return target() != nullptr; }
            bool hasInventory() const override { return any([](const auto& p) { return p->hasInventory(); }); }
            bool canUseHeld() const override
            {
                const auto* plot = target();
                return plot ? plot->canUseHeld() : any([](const auto& part){return part->canUseHeld();});
            }
            const std::string& targetHint() const override
            {
                static const std::string empty;
                const auto* plot = target();
                return plot ? plot->targetHint() : empty;
            }
            HeldItem heldItem() const override
            {
                for (const auto& part : parts)
                    if (auto held = part->heldItem(); held.kind != HeldItem::Kind::None) return held;
                return {};
            }
            std::string targetId() const override
            {
                const auto* plot = target();
                return plot ? plot->targetId() : std::string();
            }
            Piccolo::Vector3 targetPosition() const override
            {
                const auto* plot = target();
                return plot ? plot->targetPosition() : Piccolo::Vector3();
            }
            void setInteractionHint(const std::string& text) override
            { for (auto& part : parts) part->setInteractionHint(text); }
            void tick(Piccolo::Level& level, float dt) override { for (auto& part : parts) part->tick(level, dt); }
            void updateMusic(bool night, float dt) override { for (auto& part : parts) part->updateMusic(night, dt); }
            void draw(float x, float y, float w, float h) override
            { for (auto& part : parts) part->draw(x, y, w, h); }

        private:
            template <typename F> bool any(F f) const
            { for (const auto& part : parts) if (f(part)) return true; return false; }
            // The first slice that owns the current world target (plot, resident, furniture...).
            const PlayFeature* target() const
            {
                for (const auto& part : parts) if (part->hasTarget()) return part.get();
                return nullptr;
            }
            std::vector<std::unique_ptr<PlayFeature>> parts;
        };
    }

    void registerPlayFeature(std::string storyUrl, PlayFeatureFactory factory)
    {
        factories[std::move(storyUrl)].push_back(factory);
    }

    std::unique_ptr<PlayFeature> createPlayFeature(const std::string& storyUrl, const std::filesystem::path& directory)
    {
        const auto it = factories.find(storyUrl);
        if (it == factories.end() || it->second.empty()) return nullptr;
        auto composite = std::make_unique<CompositePlayFeature>();
        for (const auto& factory : it->second)
        {
            auto part = factory(directory);
            if (part) composite->add(std::move(part));
        }
        return composite;
    }
}
