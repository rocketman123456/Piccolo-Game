#pragma once

#include "runtime/function/framework/object/object_id_allocator.h"

#include "runtime/resource/res_type/common/level.h"
#include "runtime/function/interaction/interaction_system.h"
#include <memory>
#include <string>

#include <vector>

#ifndef __REFLECTION_PARSER__
#include <entt/entity/registry.hpp>

namespace Piccolo
{
    class Character;
    struct ComponentMeta;
    class GObject;
    class ObjectInstanceRes;
    class PhysicsScene;
    class AudioSourceComponent;
    class MeshComponent;
    class RigidBodyComponent;
    class TransformComponent;
    class WorldLayerComponent;

    using ObjectRecord = std::pair<GObjectID, std::shared_ptr<GObject>>;

    // Borrow the level's records without exposing or copying the EnTT storage.
    struct ObjectRange
    {
        const entt::registry::storage_for_type<ObjectRecord>& records;
        auto begin() const { return records.begin(); }
        auto end() const { return records.end(); }
        auto size() const { return records.size(); }
        bool empty() const { return records.empty(); }
    };

    /// The main class to manage all game objects
    class Level
    {
    public:
        Level()                        = default;
        Level(const Level&)            = delete;
        Level& operator=(const Level&) = delete;

        bool load(const std::string& level_res_url);
        void unload();

        bool save(const std::string& project_root = {});
        const std::string& getSaveError() const { return m_save_error; }

        void                     tick(float delta_time);
        void                     setAlternateLayer(bool alternate) { m_alternate = alternate; }
        bool                     isAlternateLayer() const { return m_alternate; }
        InteractionSystem&       interactions() { return m_interactions; }
        const InteractionSystem& interactions() const { return m_interactions; }
        void requestPassage(const InteractionView& actor) { m_interactions.requestPassage(actor, m_alternate); }
        bool restoreDoors(const Json& doors, std::string& error) { return m_interactions.restoreDoors(doors, error); }
        const std::string&       getInteractionPrompt() const { return m_interactions.prompt(); }
        const auto&              getInteractionEvents() const { return m_interactions.events(); }

        const std::string& getLevelResUrl() const { return m_level_res_url; }
        const std::string& getStoryUrl() const { return m_story_url; }
        const std::string& stringField(const std::string& key) const
        {
            static const std::string empty;
            const auto it = m_level_fields.find(key);
            return it == m_level_fields.end() ? empty : it->second.string_value();
        }
        const std::string& getTimeOfDay() const { return m_time_of_day; }

        const entt::registry& registry() const { return *m_registry; }
        template<typename... T>
        auto view()
        {
            return m_registry->view<T...>();
        }
        ObjectRange                   getAllGObjects() const { return {m_registry->storage<ObjectRecord>()}; }
        const std::vector<GObjectID>& getObjectIDs() const { return m_object_ids; }

        std::weak_ptr<GObject>   getGObjectByID(GObjectID go_id) const;
        std::weak_ptr<Character> getCurrentActiveCharacter() const { return m_current_active_character; }

        GObjectID createObject(const ObjectInstanceRes& object_instance_res);
        GObjectID insertObject(const ObjectInstanceRes& instance, std::size_t index);
        bool      canDeleteGObject(GObjectID go_id) const;
        bool      deleteGObjectByID(GObjectID go_id);
        // A null entry restores the definition (or removes an instance-only component).
        bool setComponentOverride(GObjectID id, const std::string& type, const Json& entry, std::string& error);
        bool refreshObjectDefinition(GObjectID id, const Json& definition, std::string& error);

        std::weak_ptr<PhysicsScene> getPhysicsScene() const { return m_physics_scene; }

    protected:
        std::shared_ptr<GObject> stageObject(const ObjectInstanceRes& instance, std::size_t index, const Json& definition);
        bool replaceComponent(const std::shared_ptr<GObject>& object, const ComponentMeta& meta, const Json& source,
                              const Json& entry, std::string& error);
        void                     clear();
        void                     updatePlayMode();
        void                     syncWorldLayer();
        void                     submitPointLights();
        bool                     m_playing {false};
        bool                     m_alternate {false};
        InteractionSystem        m_interactions;
        Vector3                  m_gravity;
        std::string              m_character_name;
        std::string              m_story_url;
        std::string              m_time_of_day;
        std::string              m_save_error;
        Json::object             m_level_fields;

        bool        m_is_loaded {false};
        std::string m_level_res_url;

        std::shared_ptr<entt::registry> m_registry = std::make_shared<entt::registry>();
        // Hierarchy order is also the serialized instance order.
        std::vector<GObjectID> m_object_ids;
        // Keep the same order for lights without scanning every non-light each frame.
        std::vector<entt::entity> m_point_light_entities;

        // Components use in-place storage and live until their entity is destroyed.
        struct LayerBinding
        {
            const WorldLayerComponent* layer;
            AudioSourceComponent*      audio;
            MeshComponent*             mesh;
            RigidBodyComponent*        body;
            const TransformComponent*  pose;
        };
        std::vector<LayerBinding> m_layer_bindings;

        std::shared_ptr<Character> m_current_active_character;

        std::weak_ptr<PhysicsScene> m_physics_scene;
    };
} // namespace Piccolo
#endif
