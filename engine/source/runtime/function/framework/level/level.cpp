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
#include "runtime/function/framework/component/component_meta.h"
#include "runtime/function/framework/component/camera/camera_component.h"
#include "runtime/function/framework/component/audio/audio_source_component.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/door/door_component.h"
#include "runtime/function/framework/component/lua/lua_component.h"
#include "runtime/function/framework/component/light/point_light_component.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/component/particle/particle_component.h"
#include "runtime/function/framework/component/rigidbody/rigidbody_component.h"
#include "runtime/function/framework/component/world_layer_component.h"
#include "runtime/function/render/render_system.h"
#include <algorithm>
#include <cmath>
#include <string_view>
#include <unordered_map>

namespace Piccolo
{
    void Level::clear()
    {
        m_playing      = false;
        m_alternate    = false;
        m_interactions = {};
        m_current_active_character.reset();
        for (auto& record : m_registry->storage<ObjectRecord>())
            record.second->m_registry.reset();
        m_layer_bindings.clear();
        m_registry->clear();
        m_object_ids.clear();
        m_point_light_entities.clear();

        ASSERT(g_runtime_global_context.m_physics_manager);
        g_runtime_global_context.m_physics_manager->deletePhysicsScene(m_physics_scene);
        m_physics_scene.reset();
    }

    std::shared_ptr<GObject> Level::stageObject(const ObjectInstanceRes& instance, std::size_t index, const Json& definition)
    {
        const auto entity   = m_registry->create();
        auto       object   = std::make_shared<GObject>(m_registry, entity);
        bool       prepared = false;
        try
        {
            prepared = object->prepareComponents(instance, definition);
        }
        catch (const SerializationError& error)
        {
            LOG_ERROR("Cannot decode {} ({})", instance.m_definition, error.what());
        }
        if (!prepared)
        {
            m_registry->destroy(entity);
            LOG_ERROR("Failed to load object {}", instance.m_name);
            return {};
        }
        m_registry->emplace<ObjectRecord>(entity, object->getID(), object);
        const auto position = m_object_ids.begin() + index;
        if (m_registry->all_of<PointLightComponent>(entity))
        {
            // Count only the suffix so appending during level load stays constant time.
            const auto following = std::count_if(position, m_object_ids.end(), [this](GObjectID id) {
                return m_registry->all_of<PointLightComponent>(static_cast<entt::entity>(id));
            });
            m_point_light_entities.insert(m_point_light_entities.end() - following, entity);
        }
        if (auto* layer = m_registry->try_get<WorldLayerComponent>(entity))
        {
            auto* body = m_registry->try_get<RigidBodyComponent>(entity);
            m_layer_bindings.push_back({layer, m_registry->try_get<AudioSourceComponent>(entity),
                                        m_registry->try_get<MeshComponent>(entity), body,
                                        body ? &m_registry->get<TransformComponent>(entity) : nullptr});
        }
        m_object_ids.insert(position, object->getID());
        return object;
    }

    GObjectID Level::createObject(const ObjectInstanceRes& instance)
    {
        return insertObject(instance, m_object_ids.size());
    }

    GObjectID Level::insertObject(const ObjectInstanceRes& instance, std::size_t index)
    {
        if (index > m_object_ids.size())
            return k_invalid_gobject_id;
        Json definition;
        if (!g_runtime_global_context.m_asset_manager->loadJson(instance.m_definition, definition))
            return k_invalid_gobject_id;
        auto object = stageObject(instance, index, definition);
        if (!object)
            return k_invalid_gobject_id;
        object->activateComponents();
        return object->getID();
    }

    bool Level::load(const std::string& level_res_url)
    {
        LOG_INFO("loading level: {}", level_res_url);

        Json source;
        if (m_is_loaded || !g_runtime_global_context.m_asset_manager->loadJson(level_res_url, source) ||
            !source["objects"].is_array() || (!source["triggers"].is_null() && !source["triggers"].is_array()))
            return false;
        for (const auto& item : source["objects"].array_items())
        {
            if (item["definition"].string_value().empty() ||
                (!item["instanced_components"].is_null() && !item["instanced_components"].is_array()))
                return false;
        }

        // Read every definition before activating any component. On failure the
        // existing scene keeps its physics, camera, and particle submissions.
        LevelRes level_res;
        try
        {
            Serializer::read(source, level_res);
        }
        catch (const SerializationError& error)
        {
            LOG_ERROR("Cannot decode {} ({})", level_res_url, error.what());
            return false;
        }
        std::unordered_map<std::string_view, std::shared_ptr<GObject>> targets;
        m_object_ids.reserve(level_res.m_objects.size());
        {
            // Share immutable JSON only during staging. A reload or editor insertion must see file edits.
            std::unordered_map<std::string_view, Json> definitions;
            for (const auto& instance : level_res.m_objects)
            {
                auto [it, inserted] = definitions.try_emplace(instance.m_definition);
                if (inserted && !g_runtime_global_context.m_asset_manager->loadJson(instance.m_definition, it->second))
                {
                    clear();
                    return false;
                }
                auto object = stageObject(instance, m_object_ids.size(), it->second);
                if (object && !instance.m_name.empty() && m_registry->all_of<TransformComponent>(object->entity()))
                    targets.try_emplace(instance.m_name, std::move(object));
            }
        }
        bool valid = m_object_ids.size() == level_res.m_objects.size();
        if (!level_res.m_character_name.empty() && !targets.count(level_res.m_character_name))
        {
            LOG_ERROR("Missing character {}", level_res.m_character_name);
            valid = false;
        }
        for (const auto& config : level_res.m_triggers)
        {
            if (config.m_target.empty())
                continue;
            const auto target = targets.find(config.m_target);
            if (target == targets.end())
            {
                LOG_ERROR("Missing interaction target {}", config.m_target);
                valid = false;
            }
            else if (auto* script = target->second->tryGetComponent(LuaComponent);
                     !target->second->tryGetComponent(DoorComponent) && !(script && script->hasScriptFile()))
            {
                // A legacy door is inherited from its trigger, including in the inspector.
                if (const auto* door = ComponentMeta::find("DoorComponent"))
                    target->second->bindComponent(*door, Json::object {}, true);
                else
                    valid = false;
            }
        }
        if (!valid)
        {
            clear();
            return false;
        }

        m_level_res_url  = level_res_url;
        m_gravity        = level_res.m_gravity;
        m_character_name = level_res.m_character_name;
        m_story_url      = std::move(level_res.m_story_url);
        m_time_of_day    = std::move(level_res.m_time_of_day);
        m_physics_scene  = g_runtime_global_context.m_physics_manager->createPhysicsScene(m_gravity);
        ParticleEmitterIDAllocator::reset();
        // A new load (or an editor insertion) must see edits even at the same path.
        LevelMaterials materials;
        for (auto id : m_object_ids)
            m_registry->get<ObjectRecord>(static_cast<entt::entity>(id)).second->activateComponents(&materials);

        if (!m_character_name.empty())
            m_current_active_character = std::make_shared<Character>(targets.at(m_character_name));
        for (const auto& config : level_res.m_triggers)
        {
            auto target = config.m_target.empty() ? nullptr : targets.at(config.m_target);
            m_interactions.add(config, target);
        }
        m_is_loaded = true;
        LOG_INFO("level load succeed");
        return true;
    }

    void Level::unload()
    {
        if (auto& render = g_runtime_global_context.m_render_system)
            render->getSwapContext().getLogicSwapData().m_point_lights.clear();
        m_is_loaded = false;
        clear();
        LOG_INFO("unload level: {}", m_level_res_url);
    }

    bool Level::save(const std::string& project_root)
    {
        m_save_error.clear();
        if (!m_is_loaded || m_playing || !g_is_editor_mode)
            return false;
        LOG_INFO("saving level: {}", m_level_res_url);
        LevelRes output_level_res;
        output_level_res.m_gravity        = m_gravity;
        output_level_res.m_character_name = m_character_name;
        output_level_res.m_story_url      = m_story_url;
        output_level_res.m_time_of_day    = m_time_of_day;
        m_interactions.save(output_level_res);

        // Validate the complete set of overrides before touching either copy.
        output_level_res.m_objects.reserve(m_object_ids.size());
        try
        {
            for (auto id : m_object_ids)
            {
                const auto& record = m_registry->get<ObjectRecord>(static_cast<entt::entity>(id));
                record.second->save(output_level_res.m_objects.emplace_back());
            }
        }
        catch (const SerializationError& error)
        {
            m_save_error = error.what();
            LOG_ERROR("Cannot save {}: {}", m_level_res_url, m_save_error);
            return false;
        }

        const auto& assets = g_runtime_global_context.m_asset_manager;
        const auto  json   = Serializer::write(output_level_res).dump();
        if (!project_root.empty())
        {
            const std::filesystem::path url(m_level_res_url);
            const auto                  source = std::filesystem::path(project_root) / url;
            if (url.parent_path() != "asset/level" || url.extension() != ".json" ||
                !std::filesystem::is_regular_file(source) || !AssetManager::writeJson(source, json))
            {
                LOG_ERROR("Failed to save project level {}", source.string());
                return false;
            }
        }
        if (!AssetManager::writeJson(assets->getFullPath(m_level_res_url), json))
        {
            LOG_ERROR("failed to save {}", m_level_res_url);
            return false;
        }
        LOG_INFO("level save succeed");
        return true;
    }

    void Level::updatePlayMode()
    {
        if (m_playing == !g_is_editor_mode)
            return;
        m_playing = !g_is_editor_mode;
        if (!m_playing)
        {
            m_alternate = false;
            GObject::restoreScriptEdits(*m_registry);
            view<AudioSourceComponent>().each([](AudioSourceComponent& source) { source.stop(); });
        }
        // Enter and leave play with the same authored spawn, even after moving it in the editor.
        view<TransformComponent>().each([](TransformComponent& pose) { pose.restoreAuthoredPose(); });
        view<AnimationComponent>().each([](AnimationComponent& anim) { anim.resetPlayback(); });
        view<CameraComponent>().each([](CameraComponent& camera) { camera.resetMotion(); });
        if (m_current_active_character)
        {
            auto player = m_current_active_character->getObject().lock();
            m_current_active_character->setObject(player);
            if (auto* motor = player ? player->tryGetComponent(MotorComponent) : nullptr)
                motor->resetMotion(m_current_active_character->getPosition());
        }
        m_interactions.resetDoors();
    }

    void Level::submitPointLights()
    {
        auto& render = g_runtime_global_context.m_render_system;
        if (!render)
            return;

        auto& lights = render->getSwapContext().getLogicSwapData().m_point_lights;
        lights.clear();
        if (m_point_light_entities.empty())
            return;

        // Prefer shadow requests, then preserve hierarchy order within each group.
        // Entity IDs and EnTT pool slots may be reused after an editor deletion.
        const auto& sources = m_registry->storage<PointLightComponent>();
        const auto& poses   = m_registry->storage<TransformComponent>();
        const auto& layers  = m_registry->storage<WorldLayerComponent>();
        lights.reserve(m_point_light_entities.size());
        for (bool shadows : {true, false})
        {
            for (auto entity : m_point_light_entities)
            {
                const auto& light = sources.get(entity);
                if (light.m_cast_shadows != shadows || !light.validateResource() || light.m_flux == Vector3::ZERO)
                    continue;
                if (layers.contains(entity) && layers.get(entity).m_alternate != m_alternate)
                    continue;

                const Vector3 position = poses.get(entity).getPosition();
                if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z))
                    continue;
                lights.push_back({position, light.m_flux, light.m_cast_shadows});
            }
        }
    }

    void Level::syncWorldLayer()
    {
        // The inspector and scripts can change individual memberships without switching the level.
        for (const auto& binding : m_layer_bindings)
        {
            const bool active = binding.layer->m_alternate == m_alternate;
            if (binding.audio)
                binding.audio->setEnabled(active);
            if (binding.mesh)
                binding.mesh->setVisible(active);
            if (binding.body)
                binding.body->setEnabled(active, binding.pose->getTransformConst());
        }
    }

    void Level::tick(float delta_time)
    {
        if (!m_is_loaded)
            return;

        updatePlayMode();
        // Interaction scripts may play a sound immediately, before the component tick.
        syncWorldLayer();
        m_interactions.beginFrame();
        if (m_playing)
        {
            const bool pressed = g_runtime_global_context.m_input_system->consumeInteraction();
            if (m_current_active_character)
                m_interactions.tick(m_current_active_character->getPosition(), pressed, delta_time, m_alternate);
        }

        // A phase runs across the whole registry before the next one starts.
        ComponentMeta::tickAll(*m_registry, delta_time, g_is_editor_mode);
        submitPointLights();
        if (m_playing && m_current_active_character)
            m_current_active_character->tick(delta_time);

        if (const auto physics_scene = m_physics_scene.lock())
            physics_scene->tick(delta_time);
    }

    std::weak_ptr<GObject> Level::getGObjectByID(GObjectID go_id) const
    {
        const auto entity = static_cast<entt::entity>(go_id);
        if (entt::to_integral(entity) == go_id && m_registry->valid(entity))
            if (const auto* record = m_registry->try_get<ObjectRecord>(entity))
                return record->second;
        return {};
    }

    bool Level::canDeleteGObject(GObjectID go_id) const
    {
        auto object = getGObjectByID(go_id).lock();
        return object && (!m_current_active_character || m_current_active_character->getObjectID() != go_id) &&
               !m_interactions.references(object);
    }

    bool Level::deleteGObjectByID(GObjectID go_id)
    {
        if (!canDeleteGObject(go_id))
            return false;

        const auto entity = static_cast<entt::entity>(go_id);
        if (auto render = g_runtime_global_context.m_render_system; render && m_registry->all_of<MeshComponent>(entity))
            render->getSwapContext().getLogicSwapData().addDeleteGameObject(GameObjectDesc {go_id});
        if (auto* particle = m_registry->try_get<ParticleComponent>(entity))
            particle->removeEmitter();
        if (m_registry->all_of<PointLightComponent>(entity))
            m_point_light_entities.erase(std::find(m_point_light_entities.begin(), m_point_light_entities.end(), entity));
        if (const auto* layer = m_registry->try_get<WorldLayerComponent>(entity))
            m_layer_bindings.erase(std::find_if(m_layer_bindings.begin(), m_layer_bindings.end(),
                                                [layer](const LayerBinding& binding) { return binding.layer == layer; }));
        m_registry->get<ObjectRecord>(entity).second->m_registry.reset();
        m_registry->destroy(entity);
        m_object_ids.erase(std::find(m_object_ids.begin(), m_object_ids.end(), go_id));
        return true;
    }
} // namespace Piccolo
