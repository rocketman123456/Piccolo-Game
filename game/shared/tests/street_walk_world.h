#pragma once
#include "test_world.h"
#include "street_demo.h"
#include "runtime/function/audio/audio_system.h"

namespace Narusaka::Tests
{
    struct StreetWalkWorld : TestWorld
    {
        explicit StreetWalkWorld(const char* config) : TestWorld(config)
        {
            ctx.m_audio_system = std::make_shared<Piccolo::AudioSystem>(Piccolo::AudioSystem::Output::Offline);
            level->tick(0.f);
            demo = std::make_unique<StreetDemo>(*level, StreetSettings::fromLevel(*level).story_url, 1996);
            if (!demo->error().empty()) throw std::runtime_error(demo->error());
        }

        void tick(float dt)
        {
            level->tick(dt);
            demo->tick(*level, dt, StreetDemo::Action::None);
            ctx.m_render_system->getSwapContext().getLogicSwapData().m_game_object_resource_desc.reset();
        }

    private:
        std::unique_ptr<StreetDemo> demo;
    };
}
