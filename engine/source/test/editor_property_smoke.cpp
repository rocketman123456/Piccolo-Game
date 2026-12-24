#include "editor/include/property_edit.h"
#include "runtime/core/meta/reflection/reflection_register.h"
#include "runtime/function/framework/component/camera/camera_component.h"
#include "runtime/function/framework/component/light/point_light_component.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"

#include <stdexcept>

using namespace Piccolo;

namespace
{
    void check(bool ok, const char* message)
    {
        if (!ok)
            throw std::runtime_error(message);
    }

    // Populate the real registry without loading camera or mesh rendering resources.
    struct PropertyLevel : Level
    {
        entt::registry& entities() { return *m_registry; }

        entt::entity addObject()
        {
            auto entity = m_registry->create();
            auto object = std::make_shared<GObject>(m_registry, entity);
            m_registry->emplace<ObjectRecord>(entity, object->getID(), object);
            return entity;
        }
    };

    void lights()
    {
        PropertyLevel level;
        auto entity = level.addObject();
        auto& light = level.entities().emplace<PointLightComponent>(entity);
        GObjectID id = entt::to_integral(entity);
        std::string error;
        const Vector3 start = light.m_flux, mid {5, 10, 20}, end {40, 10, 20};
        PropertyEdit drag {"PointLightComponent", {{"m_flux"}}, start, mid};
        PropertyEdit toggle {"PointLightComponent", {{"m_cast_shadows"}}, true, false};
        check(!drag.merge(toggle) && drag.merge({"PointLightComponent", {{"m_flux"}}, mid, end}),
              "A flux drag may merge only with edits to the same field");
        check(toggle.apply(level, id, true, error) && !light.m_cast_shadows && drag.apply(level, id, true, error) &&
                  light.m_flux == end && drag.apply(level, id, false, error) && light.m_flux == start &&
                  !light.m_cast_shadows,
              "Flux undo must restore the first RGB value without reverting shadows");
        check(drag.merge({"PointLightComponent", {{"m_flux"}}, end, start}) && drag.empty(),
              "Returning to the initial flux should cancel the edit");
        PropertyEdit wrong {"PointLightComponent", {{"m_flux"}}, 0.f, 2.f};
        check(!wrong.apply(level, id, true, error) && !error.empty() && light.m_flux == start,
              "A scalar edit must not overwrite a vector");
        level.entities().destroy(entity);
        auto replacement = level.addObject();
        auto& other = level.entities().emplace<PointLightComponent>(replacement);
        check(!toggle.apply(level, id, true, error) && other.m_cast_shadows,
              "A stale ID must not change an object in a recycled entity slot");
        id = entt::to_integral(replacement);
        check(toggle.apply(level, id, true, error) && !other.m_cast_shadows,
              "Rebinding an object must also rebind its property edits");
    }

    void camera()
    {
        PropertyLevel level;
        auto entity = level.addObject();
        auto& camera = level.entities().emplace<CameraComponent>(entity);
        auto field = Reflection::TypeMeta::newMetaFromName("CameraComponent").getFieldByName("m_camera_res");
        auto& parameter = static_cast<CameraComponentRes*>(field.get(&camera))->m_parameter;
        GObjectID id = entt::to_integral(entity);
        std::string error;
        PropertyEdit fov {"CameraComponent",
                          {{"m_camera_res"}, {"m_parameter", -1, "ThirdPersonCameraParameter"},
                           {"", 0, "CameraParameter"}, {"m_fov"}},
                          55.f, 75.f};
        check(!fov.apply(level, id, true, error) && !error.empty(), "Replay followed a null camera pointer");
        parameter = PICCOLO_REFLECTION_NEW(ThirdPersonCameraParameter);
        check(fov.apply(level, id, true, error) && camera.getFOVx() == 75.f &&
                  fov.apply(level, id, false, error) && camera.getFOVx() == 55.f,
              "Replay did not reach the inherited FOV inside a camera parameter");
        PICCOLO_REFLECTION_DELETE(parameter);
        parameter = PICCOLO_REFLECTION_NEW(FirstPersonCameraParameter);
        const float original = camera.getFOVx();
        check(!fov.apply(level, id, true, error) && camera.getFOVx() == original,
              "A new camera mode must not receive a previous mode's inherited property edit");
    }

    void subMeshes()
    {
        PropertyLevel level;
        auto entity = level.addObject();
        auto& mesh = level.entities().emplace<MeshComponent>(entity);
        auto field = Reflection::TypeMeta::newMetaFromName("MeshComponent").getFieldByName("m_mesh_res");
        auto& parts = static_cast<MeshComponentRes*>(field.get(&mesh))->m_sub_meshes;
        parts.resize(2);
        GObjectID id = entt::to_integral(entity);
        std::string error;
        Transform pose;
        pose.m_position.x = 7.f;
        PropertyEdit move {"MeshComponent", {{"m_mesh_res"}, {"m_sub_meshes", 1}, {"m_transform"}}, Transform {}, pose};
        auto other = move;
        other.path[1].index = 0;
        check(!move.merge(other), "Different array indices merged");
        check(move.apply(level, id, true, error) && parts[1].m_transform.m_position.x == 7.f &&
                  parts[0].m_transform.m_position.x == 0.f,
              "Edit selected the wrong sub-mesh");
        parts.reserve(parts.capacity() + 1);
        check(move.apply(level, id, false, error) && parts[1].m_transform.m_position.x == 0.f,
              "Undo used an address invalidated by array reallocation");
        parts.resize(1);
        check(!move.apply(level, id, true, error) && !error.empty() && parts[0].m_transform.m_position.x == 0.f,
              "Replay accepted a removed array element");
    }
} // namespace

int main()
{
    Reflection::TypeMetaRegister::metaRegister();
    lights();
    camera();
    subMeshes();
    Reflection::TypeMetaRegister::metaUnregister();
}
