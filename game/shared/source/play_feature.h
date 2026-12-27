#pragma once

#include "game_controls.h"
#include "gameplay.h"
#include "runtime/core/math/vector3.h"
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Piccolo { class Level; class StoryRuntime; }

namespace Narusaka
{
    // One independently registered slice of gameplay bound to a story URL.
    class PlayFeature
    {
    public:
        virtual ~PlayFeature() = default;
        virtual void bind(Piccolo::Level& level, Piccolo::StoryRuntime& story) = 0;
        virtual void detach() = 0;
        virtual bool save() const = 0;
        // Semantic entry point. True when this feature consumed the request.
        virtual bool command(Controls::Request request) = 0;
        virtual bool actionsOpen() const = 0;
        virtual int actionCount() const = 0;
        virtual bool wantsCursor() const = 0;
        virtual bool modal() const = 0;
        // A pending or running gesture: the runtime holds input until it ends or is cancelled.
        virtual bool busy() const = 0;
        virtual bool hasTarget() const = 0;
        virtual bool hasInventory() const = 0;
        virtual bool canUseHeld() const = 0;
        virtual const std::string& targetHint() const = 0;
        virtual HeldItem heldItem() const = 0;
        virtual std::string targetId() const = 0;
        virtual Piccolo::Vector3 targetPosition() const = 0;
        virtual void setInteractionHint(const std::string& text) = 0;
        virtual void tick(Piccolo::Level& level, float dt) = 0;
        virtual void updateMusic(bool night, float dt) = 0;
        virtual void draw(float x, float y, float w, float h) = 0;
    };

    using PlayFeatureFactory = std::unique_ptr<PlayFeature> (*)(const std::filesystem::path& directory);
    // Factories accumulate per URL; every registered slice is composed into one PlayFeature.
    void registerPlayFeature(std::string storyUrl, PlayFeatureFactory factory);
    std::unique_ptr<PlayFeature> createPlayFeature(const std::string& storyUrl, const std::filesystem::path& directory);
}
