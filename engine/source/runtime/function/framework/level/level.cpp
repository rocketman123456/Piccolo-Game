#include "runtime/function/framework/level/level.h"

#include "runtime/core/base/macro.h"

#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/res_type/common/level.h"

#include "runtime/engine.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/particle/particle_manager.h"
#include "runtime/function/physics/physics_manager.h"
#include "runtime/function/physics/physics_scene.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/input/input_system.h"
#include <algorithm>


namespace Piccolo
{
    void Level::clear()
    {
        m_playing = false;
        m_interactions = {};
        m_current_active_character.reset();
        m_gobjects.clear();

        ASSERT(g_runtime_global_context.m_physics_manager);
        g_runtime_global_context.m_physics_manager->deletePhysicsScene(m_physics_scene);
    }

    GObjectID Level::createObject(const ObjectInstanceRes& object_instance_res)
    {
        GObjectID object_id = ObjectIDAllocator::alloc();
        ASSERT(object_id != k_invalid_gobject_id);

        std::shared_ptr<GObject> gobject;
        try
        {
            gobject = std::make_shared<GObject>(object_id);
        }
        catch (const std::bad_alloc&)
        {
            LOG_FATAL("cannot allocate memory for new gobject");
        }

        bool is_loaded = gobject->load(object_instance_res);
        if (is_loaded)
        {
            m_gobjects.emplace(object_id, gobject);
        }
        else
        {
            LOG_ERROR("loading object " + object_instance_res.m_name + " failed");
            return k_invalid_gobject_id;
        }
        return object_id;
    }

    bool Level::load(const std::string& level_res_url)
    {
        LOG_INFO("loading level: {}", level_res_url);

        m_level_res_url = level_res_url;

        LevelRes   level_res;
        const bool is_load_success = g_runtime_global_context.m_asset_manager->loadAsset(level_res_url, level_res);
        if (is_load_success == false)
        {
            return false;
        }

        ASSERT(g_runtime_global_context.m_physics_manager);
        m_physics_scene = g_runtime_global_context.m_physics_manager->createPhysicsScene(level_res.m_gravity);
        ParticleEmitterIDAllocator::reset();

        for (const ObjectInstanceRes& object_instance_res : level_res.m_objects)
        {
            createObject(object_instance_res);
        }

        // create active character
        for (const auto& object_pair : m_gobjects)
        {
            std::shared_ptr<GObject> object = object_pair.second;
            if (object == nullptr)
                continue;

            if (level_res.m_character_name == object->getName())
            {
                m_current_active_character = std::make_shared<Character>(object);
                break;
            }
        }

        m_gravity = level_res.m_gravity;
        m_character_name = level_res.m_character_name;
        for (const auto& config : level_res.m_triggers)
        {
            std::shared_ptr<GObject> target;
            if (!config.m_target.empty())
            {
                for (const auto& entry : m_gobjects)
                    if (entry.second->getName() == config.m_target && entry.second->tryGetComponent(TransformComponent))
                    {
                        target = entry.second;
                        break;
                    }
                if (!target)
                    LOG_ERROR("Missing interaction target {}", config.m_target);
            }
            m_interactions.add(config, target);
        }
        m_is_loaded = true;

        LOG_INFO("level load succeed");

        return true;
    }

    void Level::unload()
    {
        m_is_loaded = false;
        clear();
        LOG_INFO("unload level: {}", m_level_res_url);
    }

    bool Level::save(const std::string& project_root)
    {
        if (m_playing || !g_is_editor_mode)
            return false;
        LOG_INFO("saving level: {}", m_level_res_url);
        LevelRes output_level_res;
        output_level_res.m_gravity = m_gravity;
        output_level_res.m_character_name = m_character_name;
        m_interactions.save(output_level_res);

        std::vector<GObjectID> ids;
        for (const auto& [id, object] : m_gobjects)
            if (object)
                ids.push_back(id);
        std::sort(ids.begin(), ids.end());
        output_level_res.m_objects.reserve(ids.size());
        for (auto id : ids)
            m_gobjects.at(id)->save(output_level_res.m_objects.emplace_back());

        const auto& assets = g_runtime_global_context.m_asset_manager;
        const auto json = Serializer::write(output_level_res).dump();
        if (!project_root.empty())
        {
            const std::filesystem::path url(m_level_res_url);
            const auto source = std::filesystem::path(project_root) / url;
            if (url.parent_path() != "asset/level" || url.extension() != ".json" ||
                !std::filesystem::is_regular_file(source) || !AssetManager::writeJson(source, json))
            {
                LOG_ERROR("Failed to save project level {}", source.string());
                return false;
            }
        }
        const bool is_save_success = AssetManager::writeJson(assets->getFullPath(m_level_res_url), json);

        if (is_save_success == false)
        {
            LOG_ERROR("failed to save {}", m_level_res_url);
        }
        else
        {
            LOG_INFO("level save succeed");
        }

        return is_save_success;
    }

    void Level::updatePlayMode()
    {
        if (m_playing == !g_is_editor_mode)
            return;
        m_playing = !g_is_editor_mode;
        if (!m_playing)
        {
            for (const auto& entry : m_gobjects)
                if (auto* pose = entry.second->tryGetComponent(TransformComponent))
                    pose->restoreAuthoredPose();
            if (m_current_active_character)
            {
                auto player = m_current_active_character->getObject().lock();
                m_current_active_character->setObject(player);
                if (auto* motor = player ? player->tryGetComponent(MotorComponent) : nullptr)
                    motor->resetMotion(m_current_active_character->getPosition());
            }
        }
        m_interactions.resetDoors();
    }

    void Level::tick(float delta_time)
    {
        if (!m_is_loaded)
        {
            return;
        }

        updatePlayMode();
        m_interactions.beginFrame();
        if (!g_is_editor_mode)
        {
            const bool pressed = g_runtime_global_context.m_input_system->consumeInteraction();
            if (m_current_active_character)
                m_interactions.tick(m_current_active_character->getPosition(), pressed, delta_time);
        }

        // Commit moving obstacles before the player motor queries the physics scene.
        auto player = m_current_active_character ? m_current_active_character->getObject().lock() : nullptr;
        for (const auto& entry : m_gobjects)
            if (entry.second != player)
                entry.second->tick(delta_time);
        if (player)
        {
            player->tick(delta_time);
            if (m_playing)
                m_current_active_character->tick(delta_time);
        }

        std::shared_ptr<PhysicsScene> physics_scene = m_physics_scene.lock();
        if (physics_scene)
        {
            physics_scene->tick(delta_time);
        }
    }

    std::weak_ptr<GObject> Level::getGObjectByID(GObjectID go_id) const
    {
        auto iter = m_gobjects.find(go_id);
        if (iter != m_gobjects.end())
        {
            return iter->second;
        }

        return std::weak_ptr<GObject>();
    }

    void Level::deleteGObjectByID(GObjectID go_id)
    {
        auto iter = m_gobjects.find(go_id);
        if (iter != m_gobjects.end())
        {
            std::shared_ptr<GObject> object = iter->second;
            if (object)
            {
                if (m_current_active_character && m_current_active_character->getObjectID() == object->getID())
                {
                    m_current_active_character->setObject(nullptr);
                }
            }
        }

        m_gobjects.erase(go_id);
    }

} // namespace Piccolo
