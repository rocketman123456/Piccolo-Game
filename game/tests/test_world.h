#pragma once
#include "runtime/core/base/macro.h"
#include "runtime/core/meta/reflection/reflection_register.h"
#include "runtime/engine.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/input/input_system.h"
#include "runtime/function/physics/physics_manager.h"
#include "runtime/function/physics/physics_scene.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/render/window_system.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"
#include <stdexcept>

namespace Narusaka::Tests
{
    struct TestWorld
    {
        Piccolo::RuntimeGlobalContext& ctx {Piccolo::g_runtime_global_context};
        std::shared_ptr<Piccolo::Level> level;
        std::shared_ptr<Piccolo::Character> player;
        std::shared_ptr<Piccolo::PhysicsScene> scene;

        explicit TestWorld(const char* config, Piccolo::Vector3 spawn = Piccolo::Vector3::ZERO)
        {
            using namespace Piccolo;
            Reflection::TypeMetaRegister::metaRegister();
            ctx.m_config_manager = std::make_shared<ConfigManager>();
            ctx.m_config_manager->initialize(config);
            ctx.m_logger_system = std::make_shared<LogSystem>();
            ctx.m_asset_manager = std::make_shared<AssetManager>();
            ctx.m_physics_manager = std::make_shared<PhysicsManager>();
            ctx.m_physics_manager->initialize();
            ctx.m_input_system = std::make_shared<InputSystem>();
            ctx.m_render_system = std::make_shared<RenderSystem>(ctx.m_asset_manager);
            ctx.m_world_manager = std::make_shared<WorldManager>();
            ctx.m_world_manager->initialize();
            g_is_editor_mode = true;
            ctx.m_world_manager->tick(0);
            g_is_editor_mode = false;
            level = ctx.m_world_manager->getCurrentActiveLevel().lock();
            if (!level)
                throw std::runtime_error("Level failed to load");
            player = level->getCurrentActiveCharacter().lock();
            scene = level->getPhysicsScene().lock();
            if (!player || !scene || !player->getObject().lock() || player->getObject().lock()->getName() != "Ritsu" ||
                (player->getPosition()-spawn).squaredLength() > 0.001f)
                throw std::runtime_error("Unexpected player or spawn");
        }

        ~TestWorld()
        {
            player.reset();
            scene.reset();
            level.reset();
            ctx.shutdownSystems();
            Piccolo::Reflection::TypeMetaRegister::metaUnregister();
        }
    };
}
