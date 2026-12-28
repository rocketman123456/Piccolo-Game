#include "runtime/function/framework/level/level.h"

#include "runtime/core/base/macro.h"

#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/res_type/common/level.h"

#include "runtime/engine.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/framework/object/prefab_patch.h"
#include "runtime/function/framework/object/prefab_definition.h"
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
        m_level_fields.clear();
        m_current_active_character.reset();
        // External handles can outlive the level. Detach them before the registry reuses entity IDs.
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
        std::string error;
        if (!loadPrefab(*g_runtime_global_context.m_asset_manager, instance.m_definition, definition, error))
        {
            LOG_ERROR("{}", error);
            return k_invalid_gobject_id;
        }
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
        // Both lookup tables borrow strings from level_res. Keep the instance names and paths
        // stable until character and trigger binding is complete.
        std::unordered_map<std::string_view, std::shared_ptr<GObject>> targets;
        m_object_ids.reserve(level_res.m_objects.size());
        {
            // Share immutable JSON only during staging. A reload or editor insertion must see file edits.
            std::unordered_map<std::string_view, Json> definitions;
            for (const auto& instance : level_res.m_objects)
            {
                auto [it, inserted] = definitions.try_emplace(instance.m_definition);
                std::string error;
                if (inserted && !loadPrefab(*g_runtime_global_context.m_asset_manager, instance.m_definition, it->second, error))
                {
                    LOG_ERROR("{}", error);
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
                if (target->second->definitionHas("DoorComponent"))
                {
                    LOG_ERROR("Suppressed door is required by trigger {}", config.m_target);
                    valid = false;
                    continue;
                }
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

        // Only instances are editable. Keep authoring metadata and the original trigger
        // records together: expanding defaults or rounding floats breaks rebake identity.
        for (const auto& [key, value] : source.object_items())
            if (key != "objects")
                m_level_fields.emplace(key, value);
        m_level_res_url  = level_res_url;
        m_gravity        = level_res.m_gravity;
        m_character_name = level_res.m_character_name;
        m_story_url      = std::move(level_res.m_story_url);
        m_time_of_day    = std::move(level_res.m_time_of_day);
        // Activation may create bodies and emitters. Only start it after all cross-object checks pass.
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
        // Validate the complete set of overrides before touching either copy.
        Json::array objects;
        objects.reserve(m_object_ids.size());
        try
        {
            for (auto id : m_object_ids)
            {
                const auto& record = m_registry->get<ObjectRecord>(static_cast<entt::entity>(id));
                ObjectInstanceRes instance;
                record.second->save(instance);
                objects.push_back(Serializer::write(instance));
            }
        }
        catch (const SerializationError& error)
        {
            m_save_error = error.what();
            LOG_ERROR("Cannot save {}: {}", m_level_res_url, m_save_error);
            return false;
        }

        const auto& assets = g_runtime_global_context.m_asset_manager;
        auto fields = m_level_fields;
        fields.emplace("objects", std::move(objects));
        const auto json = Json(std::move(fields)).dump();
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
        // Use this tick's committed pose, not the camera or last tick's character snapshot.
        const auto player = m_current_active_character ?
            poses.get(static_cast<entt::entity>(m_current_active_character->getObjectID())).getPosition() : Vector3::ZERO;
        lights.reserve(m_point_light_entities.size());
        for (bool shadows : {true, false})
        {
            for (auto entity : m_point_light_entities)
            {
                const auto& light = sources.get(entity);
                if (shadows && !light.m_cast_shadows)
                    continue;
                const Vector3 position = poses.get(entity).getPosition();
                const float range = light.m_player_shadow_distance;
                const bool cast = light.m_cast_shadows && (range == 0.f ||
                    (m_current_active_character && (position - player).squaredLength() <= range * range));
                if (cast != shadows || !light.validateResource() || light.m_flux == Vector3::ZERO)
                    continue;
                if (layers.contains(entity) && layers.get(entity).m_alternate != m_alternate)
                    continue;
                if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z))
                    continue;
                lights.push_back({position, light.m_flux, cast});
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
            {
                const auto& player = *m_current_active_character;
                const auto scene = m_physics_scene.lock();
                const auto* rigid = player.getObject().lock()->tryGetComponent(RigidBodyComponent);
                m_interactions.tick({player.getPosition(), player.getRotation() * Vector3::NEGATIVE_UNIT_Y, scene.get(),
                                     rigid ? rigid->getBodyID() : s_invalid_rigidbody_id}, pressed, delta_time, m_alternate);
            }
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

    bool Level::setComponentOverride(GObjectID id, const std::string& type, const Json& entry, std::string& error)
    {
        auto object = getGObjectByID(id).lock();
        const auto* meta = ComponentMeta::find(type);
        if (!object || !meta || !g_is_editor_mode || m_playing)
        {
            error = "Component editing requires a live edit-mode object and a registered type";
            return false;
        }
        const auto& bindings = object->m_bindings;
        auto slot = std::find_if(bindings.begin(), bindings.end(), [meta](const auto& b) { return b.meta == meta; });
        const Json source = slot == bindings.end() ? Json() : slot->source;
        return replaceComponent(object, *meta, source, entry, error);
    }

    bool Level::replaceComponent(const std::shared_ptr<GObject>& object, const ComponentMeta& componentMeta,
                                 const Json& source, const Json& entry, std::string& error)
    {
        const auto* meta = &componentMeta;
        const std::string type = meta->name;
        const auto entity = object->entity();
        const auto id = object->getID();
        auto& bindings = object->m_bindings;
        auto slot = std::find_if(bindings.begin(), bindings.end(), [meta](const auto& b) { return b.meta == meta; });
        const bool inherit = !source.is_null() && !entry["$context"].is_object();
        const bool present = !PrefabPatch::removed(entry) && (!entry.is_null() || !source.is_null());
        const auto kind = meta->type;
        const bool transform = kind == entt::type_hash<TransformComponent>::value();
        if ((present && meta->requires_transform && !m_registry->all_of<TransformComponent>(entity)) ||
            (!present && transform && (std::any_of(bindings.begin(), bindings.end(), [&](const auto& b) {
                return b.meta->requires_transform && b.meta->get(*m_registry, entity);
            }) || !canDeleteGObject(id))) ||
            (!present && (kind == entt::type_hash<DoorComponent>::value() || kind == entt::type_hash<LuaComponent>::value()) &&
             m_interactions.references(object)) ||
            (present && kind == entt::type_hash<DoorComponent>::value() && !object->hasComponent(type) &&
             m_interactions.references(object)))
        {
            error = "Component is required by this object's composition, character or interaction";
            return false;
        }
        Json context, baseline;
        try
        {
            PrefabPatch::validateEntry(entry, type, !source.is_null());
            if (present)
            {
                context = inherit ? source : entry["$context"];
                if (entry["$edit"].is_array())
                {
                    baseline = meta->normalize(source, false);
                    context = PrefabPatch::apply(baseline, entry["$edit"]);
                }
                // Verify before retiring the old component, its physics body or renderer submissions.
                meta->normalize(context, true);
            }
        }
        catch (const SerializationError& e) { error = type + ": " + e.what(); return false; }

        auto* previous = meta->get(*m_registry, entity);
        const auto* oldLayer = m_registry->try_get<WorldLayerComponent>(entity);
        if (oldLayer)
        {
            auto it = std::find_if(m_layer_bindings.begin(), m_layer_bindings.end(), [oldLayer](const auto& b) { return b.layer == oldLayer; });
            if (it != m_layer_bindings.end())
            {
                if (!present && kind == entt::type_hash<WorldLayerComponent>::value())
                {
                    if (it->audio) it->audio->setEnabled(true);
                    if (it->mesh) it->mesh->setVisible(true);
                    if (it->body) it->body->setEnabled(true, it->pose->getTransformConst());
                }
                m_layer_bindings.erase(it);
            }
        }
        const bool wasPresent = previous != nullptr;
        const bool light = kind == entt::type_hash<PointLightComponent>::value();
        if (previous)
        {
            if (light) m_point_light_entities.erase(std::find(m_point_light_entities.begin(), m_point_light_entities.end(), entity));
            if (kind == entt::type_hash<MeshComponent>::value() && !present && g_runtime_global_context.m_render_system)
                g_runtime_global_context.m_render_system->getSwapContext().getLogicSwapData().addDeleteGameObject(GameObjectDesc {id});
            if (kind == entt::type_hash<ParticleComponent>::value()) static_cast<ParticleComponent*>(previous)->removeEmitter();
            if (kind == entt::type_hash<RigidBodyComponent>::value())
                static_cast<RigidBodyComponent*>(previous)->setEnabled(false, object->tryGetComponent(TransformComponent)->getTransformConst());
            meta->remove(*m_registry, entity);
        }
        if (present)
        {
            auto& component = meta->emplace(*m_registry, entity, context);
            component.postLoadResource(object);
            if (kind == entt::type_hash<MeshComponent>::value() && g_runtime_global_context.m_render_system &&
                (!oldLayer || oldLayer->m_alternate == m_alternate))
                g_runtime_global_context.m_render_system->getSwapContext().getLogicSwapData().cancelGameObjectDeletion(id);
            if (inherit && baseline.is_null()) baseline = Reflection::TypeMeta::writeByName(type, dynamic_cast<void*>(&component));
            if (light)
            {
                const auto pos = std::find(m_object_ids.begin(), m_object_ids.end(), id);
                const auto following = std::count_if(pos + 1, m_object_ids.end(), [&](auto later) {
                    return m_registry->all_of<PointLightComponent>(static_cast<entt::entity>(later));
                });
                m_point_light_entities.insert(m_point_light_entities.end() - following, entity);
            }
        }
        if (present || !source.is_null())
        {
            GObject::Binding next {meta, inherit, std::move(baseline), source};
            if (slot == bindings.end()) bindings.push_back(std::move(next));
            else *slot = std::move(next);
        }
        else if (slot != bindings.end()) bindings.erase(slot);

        if (transform || kind == entt::type_hash<AnimationComponent>::value())
            if (auto* mesh = m_registry->try_get<MeshComponent>(entity)) mesh->bindMeshes(object, nullptr);
        if (transform && present && wasPresent)
            if (auto* particle = object->tryGetComponent(ParticleComponent))
            {
                particle->removeEmitter();
                particle->postLoadResource(object);
            }
        if (present && transform && wasPresent)
            if (auto* body = object->tryGetComponent(RigidBodyComponent))
                body->updateGlobalTransform(object->tryGetComponent(TransformComponent)->getTransformConst(), true);
        if (present && (transform || kind == entt::type_hash<DoorComponent>::value()) && m_interactions.references(object))
            if (auto* door = object->tryGetComponent(DoorComponent)) door->bind(object->tryGetComponent(TransformComponent)->getPosition());
        if (transform && present && m_current_active_character && m_current_active_character->getObjectID() == id)
            m_current_active_character->setObject(object);
        if (auto* layer = m_registry->try_get<WorldLayerComponent>(entity))
        {
            auto* body = m_registry->try_get<RigidBodyComponent>(entity);
            m_layer_bindings.push_back({layer, m_registry->try_get<AudioSourceComponent>(entity),
                m_registry->try_get<MeshComponent>(entity), body, body ? &m_registry->get<TransformComponent>(entity) : nullptr});
            syncWorldLayer();
        }
        error.clear();
        return true;
    }
    bool Level::refreshObjectDefinition(GObjectID id, const Json& definition, std::string& error)
    {
        const auto object = getGObjectByID(id).lock();
        if (!object || !g_is_editor_mode || m_playing || !definition["components"].is_array())
        {
            error = "Cannot reload this object definition";
            return false;
        }
        // Prepare every affected component and dependency before publishing the first change.
        // Retain whole instance components verbatim, including those whose definition disappeared.
        struct Change { const ComponentMeta* meta; Json source, entry; int phase; };
        std::vector<Change> changes;
        auto staging = std::make_shared<entt::registry>();
        GObject candidate(staging, staging->create());
        try
        {
            ObjectInstanceRes instance;
            object->save(instance);
            std::unordered_map<const ComponentMeta*, Json> sources, entries;
            for (const auto& item : definition["components"].array_items())
            {
                const auto* meta = ComponentMeta::find(item["$typeName"].string_value());
                if (!meta || !item["$context"].is_object() || !sources.emplace(meta, item["$context"]).second)
                    throw SerializationError("Invalid or duplicate definition component");
            }
            auto& overrides = instance.m_instanced_components;
            overrides.erase(std::remove_if(overrides.begin(), overrides.end(), [&](const auto& item) {
                return PrefabPatch::removed(item) && !sources.count(ComponentMeta::find(item["$typeName"].string_value()));
            }), overrides.end());
            for (const auto& item : overrides) entries.emplace(ComponentMeta::find(item["$typeName"].string_value()), item);
            if (!candidate.prepareComponents(instance, definition)) throw SerializationError("Invalid prefab composition");
            const bool target = m_interactions.references(object);
            if (target && object->hasComponent("DoorComponent") && !sources.count(ComponentMeta::find("DoorComponent")) &&
                !entries.count(ComponentMeta::find("DoorComponent")))
            {
                // Level triggers introduce an implicit inherited door when the asset has no driver.
                const auto* door = ComponentMeta::find("DoorComponent");
                sources.emplace(door, Json::object {});
                candidate.bindComponent(*door, Json::object {}, true);
            }
            if ((!canDeleteGObject(id) && !candidate.hasComponent("TransformComponent")) ||
                (target && ((object->hasComponent("DoorComponent") != candidate.hasComponent("DoorComponent")) ||
                            (object->hasComponent("LuaComponent") && !candidate.hasComponent("LuaComponent")))))
                throw SerializationError("Definition would detach a required character or interaction component");
            auto plan = [&](const ComponentMeta* meta, const Json& source) {
                const auto entry = entries.find(meta);
                const bool present = meta->get(*staging, candidate.entity());
                const bool transform = meta->type == entt::type_hash<TransformComponent>::value();
                changes.push_back({meta, source, entry == entries.end() ? Json() : entry->second,
                    transform ? (present ? 0 : 3) : present ? 2 : 1});
            };
            for (const auto& old : object->m_bindings)
            {
                const auto found = sources.find(old.meta);
                const Json source = found == sources.end() ? Json() : found->second;
                if (source != old.source) plan(old.meta, source);
                if (found != sources.end()) sources.erase(found);
            }
            for (const auto& next : candidate.m_bindings)
                if (sources.count(next.meta)) plan(next.meta, next.source);
        }
        catch (const SerializationError& e) { error = object->getDefinition() + ": " + e.what(); return false; }

        std::stable_sort(changes.begin(), changes.end(), [](const auto& a, const auto& b) { return a.phase < b.phase; });
        for (const auto& change : changes)
        {
            if (change.entry["$context"].is_object())
            {
                // A whole override shadows every field, so no runtime resource needs to be recreated.
                for (auto& binding : object->m_bindings)
                    if (binding.meta == change.meta) { binding.source = change.source; break; }
            }
            else if (!replaceComponent(object, *change.meta, change.source, change.entry, error)) return false;
        }
        error.clear();
        return true;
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
