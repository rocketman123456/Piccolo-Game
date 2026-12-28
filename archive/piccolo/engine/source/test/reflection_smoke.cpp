#include "runtime/core/base/macro.h"
#include "runtime/core/meta/meta_example.h"
#include "runtime/core/meta/reflection/reflection_register.h"
#include "_generated/serializer/all_serializer.h"
#include "runtime/engine.h"
#include "runtime/function/framework/component/audio/audio_source_component.h"
#include "runtime/function/framework/component/camera/camera_component.h"
#include "runtime/function/framework/component/component_meta.h"
#include "runtime/function/framework/component/light/point_light_component.h"
#include "runtime/function/framework/component/lua/lua_component.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/resource/res_type/components/mesh.h"
#include "runtime/resource/res_type/global/global_rendering.h"

#include <entt/core/hashed_string.hpp>
#include <entt/meta/resolve.hpp>

#include <stdexcept>
#include <string_view>

using namespace Piccolo;

static void check(bool success, const char* message)
{
    if (!success)
        throw std::runtime_error(message);
}

static void checkFields()
{
    DirectionalLight sun {};
    Serializer::read(Json::object {}, sun);
    check(sun.m_cast_shadows, "Legacy lighting settings should enable directional shadows");
    Serializer::read(Json::object {{"cast_shadows", false}}, sun);
    check(!sun.m_cast_shadows && Serializer::write(sun)["cast_shadows"] == Json(false),
          "Directional shadow switch did not round trip");

    Test1 derived {};
    int   first = 4, second = 9;
    derived.m_int_vector.push_back(&first);
    const auto                                        type  = Reflection::TypeMeta::newMetaFromName("Test1");
    Reflection::ReflectionInstance*                   bases = nullptr;
    const int                                         count = type.getBaseClassReflectionInstanceList(bases, &derived);
    std::unique_ptr<Reflection::ReflectionInstance[]> owner(bases);
    check(count == 1 && bases[0].m_instance == static_cast<BaseTest*>(&derived), "Missing inherited instance");
    const auto& base = bases[0].m_meta;
    check(base.fields().size() == 2 && base.getFieldByName("m_int").get(bases[0].m_instance) == &derived.m_int,
          "Inherited field address mismatch");
    const auto                field = base.getFieldByName("m_int_vector");
    Reflection::ArrayAccessor array;
    check(field.isArrayType() && Reflection::TypeMeta::newArrayAccessorFromName(field.getFieldTypeName(), array),
          "Missing reflected vector");
    auto* values = field.get(bases[0].m_instance);
    int*  value  = &second;
    array.set(0, values, &value);
    check(array.getSize(values) == 1 && array.get(0, values) == &derived.m_int_vector.front() &&
              derived.m_int_vector.front() == value && !array.get(-1, values) && !array.get(1, values),
          "Invalid vector access");
    check(!Reflection::TypeMeta::newArrayAccessorFromName("Missing", array) && !array.get(0, values),
          "Failed lookup retained previous array type");
}

static void checkFieldDescriptors()
{
    for (float invalid : {0.f, 180.f})
    {
        CameraParameter camera;
        bool rejected = false;
        try { Serializer::read(Json::object {{"fov", invalid}}, camera); }
        catch (const SerializationError& error) { rejected = std::string(error.what()).find("fov") != std::string::npos; }
        check(rejected, "Camera field bound was not enforced during decoding");
    }
    const auto audio = Reflection::TypeMeta::newMetaFromName("AudioSourceComponent");
    check(audio.isValid(), "AudioSourceComponent is not reflected");
    const auto volume = audio.getFieldByName("m_volume");
    const auto pitch  = audio.getFieldByName("m_pitch");
    const auto clip   = audio.getFieldByName("m_clip");
    check(volume.isValid() && pitch.isValid() && clip.isValid(), "Missing audio fields");
    const auto& volume_spec = volume.descriptor();
    check(volume_spec.label && std::string_view(volume_spec.label) == "Volume" &&
              volume_spec.widget && std::string_view(volume_spec.widget) == "Slider" &&
              volume_spec.min && *volume_spec.min == 0.f && volume_spec.max && *volume_spec.max == 1.f &&
              volume_spec.step == 0.01f && volume_spec.accepts(0.f) && volume_spec.accepts(1.f) &&
              !volume_spec.accepts(-.1f) && !volume_spec.accepts(1.1f) && !volume_spec.readOnly,
          "Volume descriptor does not round-trip its slider bounds");
    const auto& pitch_spec = pitch.descriptor();
    check(pitch_spec.min && *pitch_spec.min == .5f && pitch_spec.max && *pitch_spec.max == 2.f &&
          pitch_spec.accepts(.5f) && !pitch_spec.accepts(.49f),
          "Pitch descriptor lost its range");
    const auto& clip_spec = clip.descriptor();
    check(clip_spec.assetType && std::string_view(clip_spec.assetType) == "AudioClip",
          "Audio clip descriptor lost its asset type");
    // Unannotated fields must return empty strings, never null pointers.
    const auto plain = Reflection::TypeMeta::newMetaFromName("Vector3").getFieldByName("x");
    check(plain.isValid(), "Missing unannotated field");
    const auto& loop_spec = plain.descriptor();
    check(loop_spec.label && !*loop_spec.label && loop_spec.category && !*loop_spec.category &&
              loop_spec.unit && !*loop_spec.unit && loop_spec.widget && !*loop_spec.widget &&
              loop_spec.assetType && !*loop_spec.assetType && loop_spec.apply && !*loop_spec.apply &&
              loop_spec.options && !*loop_spec.options && !loop_spec.min && !loop_spec.max &&
              loop_spec.step == 0.f && !loop_spec.readOnly && loop_spec.accepts(-100.f),
          "Unannotated descriptor is not an empty default");

    const auto light = Reflection::TypeMeta::newMetaFromName("PointLightComponent");
    const auto  flux = light.getFieldByName("m_flux");
    check(flux.isValid(), "Missing point light fields");
    const auto& flux_spec = flux.descriptor();
    check(flux_spec.widget && std::string_view(flux_spec.widget) == "RadiantFlux" &&
              flux_spec.unit && std::string_view(flux_spec.unit) == "W",
          "Point light flux descriptor lost its widget");

    const auto camera = Reflection::TypeMeta::newMetaFromName("CameraParameter");
    const auto  fov   = camera.getFieldByName("m_fov");
    const auto& fov_spec = fov.descriptor();
    check(fov.isValid() && fov_spec.widget && std::string_view(fov_spec.widget) == "Slider" &&
              fov_spec.accepts(.5f) && fov_spec.accepts(179.5f) &&
              fov_spec.accepts(50.f) && !fov_spec.accepts(180.f) && !fov_spec.accepts(0.f),
          "Camera fov descriptor lost its bounds");

    const auto mesh      = Reflection::TypeMeta::newMetaFromName("SubMeshRes");
    const auto  obj_file = mesh.getFieldByName("m_obj_file_ref");
    const auto  material = mesh.getFieldByName("m_material");
    const auto  transform = mesh.getFieldByName("m_transform");
    check(obj_file.isValid() && material.isValid() && transform.isValid(), "Missing mesh fields");
    check(std::string_view(obj_file.descriptor().assetType) == "Mesh" &&
              std::string_view(obj_file.descriptor().apply) == "Rebuild",
          "Mesh file descriptor must rebuild on edit");
    check(std::string_view(material.descriptor().assetType) == "Material" &&
              std::string_view(material.descriptor().apply) == "Rebind",
          "Material descriptor must rebind on edit");
    check(std::string_view(transform.descriptor().apply) == "Rebind" && !*transform.descriptor().assetType,
          "Transform descriptor must rebind on edit");
    const auto sub_meshes = Reflection::TypeMeta::newMetaFromName("MeshComponentRes")
                                .getFieldByName("m_sub_meshes")
                                .descriptor();
    check(std::string_view(sub_meshes.widget) == "List" &&
              std::string_view(sub_meshes.assetType) == "Mesh" &&
              std::string_view(sub_meshes.apply) == "Rebuild",
          "Sub mesh list descriptor lost its list widget");

    // Invalid descriptors fall back to the default instead of null pointers.
    const auto missing = Reflection::TypeMeta::newMetaFromName("Missing");
    check(!missing.getFieldByName("m_anything").isValid() &&
              !missing.getFieldByName("m_anything").descriptor().readOnly &&
              missing.getFieldByName("m_anything").descriptor().accepts(0.f),
          "Invalid field accessor has no default descriptor");
}

static void checkLua()
{
    auto                 registry = std::make_shared<entt::registry>();
    const auto           entity   = registry->create();
    auto                 object   = std::make_shared<GObject>(registry, entity);
    const auto*          motor    = ComponentMeta::find("MotorComponent");
    const auto*          lua      = ComponentMeta::find("LuaComponent");
    const ComponentMeta* resolved = entt::resolve(entt::hashed_string::value("MotorComponent")).custom();
    check(motor && motor == resolved && lua && !ComponentMeta::find("Vector3") && !ComponentMeta::find("Component") &&
              !ComponentMeta::find("Missing"),
          "Incorrect EnTT component metadata");

    auto&      component = motor->emplace(*registry, entity, Json::object {{"is_moving", true}});
    const auto type      = Reflection::TypeMeta::newMetaFromName(motor->name);
    check(&component == object->tryGetComponent(MotorComponent) && &component == object->findComponent(motor->name) &&
              type.methods().size() == 1 && type.getMethodByName("getOffStuckDead").isValid(),
          "Typed and dynamic component lookups disagree");
    const auto* camera = ComponentMeta::find("CameraComponent");
    check(camera && motor->requires_transform && !lua->requires_transform, "Missing component traits");
    try
    {
        camera->emplace(*registry, entity, Json::object {});
        check(false, "Missing camera parameters were accepted");
    }
    catch (const SerializationError&)
    {
        check(!registry->all_of<CameraComponent>(entity), "Invalid camera stayed in the registry");
    }
    auto& instance =
        camera->emplace(*registry,
                        entity,
                        Json::object {{"camera_res",
                                       Json::object {{"parameter",
                                                      Json::object {{"$typeName", "ThirdPersonCameraParameter"},
                                                                    {"$context", Json::object {}}}}}}});
    auto res     = Reflection::TypeMeta::newMetaFromName(camera->name).getFieldByName("m_camera_res");
    auto field   = Reflection::TypeMeta::newMetaFromName("CameraComponentRes").getFieldByName("m_parameter");
    auto pointer = field.getPointee(res.get(&instance));
    check(field.isReflectionPtr() && !res.isReflectionPtr() && !field.getPointee(nullptr).m_instance &&
              pointer.m_instance && pointer.m_meta.getTypeName() == "ThirdPersonCameraParameter",
          "The inspector cannot resolve the concrete camera parameter");
    const auto script = R"lua(
        assert(get_bool(GameObject, "MotorComponent.m_is_moving"))
        set_float(GameObject, "MotorComponent.m_motor_res.m_jump_height", 7.5)
        assert(get_float(GameObject, "MotorComponent.m_motor_res.m_jump_height") == 7.5)
        set_float(GameObject, "CameraComponent.m_camera_res.m_parameter.m_horizontal_offset", 4.5)
        set_bool(GameObject, "MotorComponent.m_is_moving", false)
        invoke(GameObject, "MotorComponent.getOffStuckDead")
    )lua";
    lua->emplace(*registry, entity, Json::object {{"lua_script", script}}).postLoadResource(object);
    g_editor_tick_component_types = {"LuaComponent"};
    ComponentMeta::tickAll(*registry, 0.01f, true);
    const auto        saved = Reflection::TypeMeta::writeByName(motor->name, &component);
    MotorComponentRes decoded;
    Serializer::read(saved["motor_res"], decoded);
    check(!decoded.m_controller_config &&
              Reflection::TypeMeta::writeByName(camera->name,
                                                &instance)["camera_res"]["parameter"]["$context"]["horizontal_offset"]
                      .number_value() == 4.5,
          "Polymorphic or empty resource field did not round-trip");
    check(saved["motor_res"]["jump_height"].number_value() == 7.5 &&
              !registry->get<MotorComponent>(entity).getIsMoving(),
          "Lua changes did not reach the registry and serializer");

    LuaComponent::set<float>(object, "MotorComponent.m_is_moving", 1.f);
    LuaComponent::set<bool>(object, "MotorComponent.m_motor_res.m_jump_height", true);
    check(!LuaComponent::get<bool>(object, "MotorComponent.m_is_moving") &&
              LuaComponent::get<float>(object, "MotorComponent.m_motor_res.m_jump_height") == 7.5f &&
              !LuaComponent::get<bool>(object, "MotorComponent.m_motor_res.m_jump_height") &&
              !LuaComponent::get<bool>(object, "MotorComponent..m_is_moving") &&
              !LuaComponent::get<bool>(object, nullptr),
          "Lua accepted an invalid field or type");
    registry->destroy(entity);
    check(!object->findComponent(motor->name) && !LuaComponent::get<bool>(object, "MotorComponent.m_is_moving"),
          "Destroyed entity remained visible to Lua");
    std::weak_ptr<GObject> stale = object;
    object.reset();
    check(stale.expired() && !LuaComponent::get<bool>(stale, "MotorComponent.m_is_moving"),
          "Expired Lua object did not return a default");
    LuaComponent::invoke(stale, "MotorComponent.getOffStuckDead");
}

static void checkTransformSchedule()
{
    entt::registry registry;
    const auto* meta = ComponentMeta::find("TransformComponent");
    const auto entity = registry.create();
    auto& pose = static_cast<TransformComponent&>(meta->emplace(registry, entity, Json::object {}));
    const auto tick = [&] { ComponentMeta::tickAll(registry, 0.f, false); };
    tick();
    check(pose.isDirty(), "Initial pose was not published");
    tick();
    check(!pose.isDirty(), "Dirty pose lasted more than one frame");
    pose.setPosition({1, 2, 3});
    pose.getTransform().m_position.x = 4;
    tick();
    check(pose.isDirty() && pose.revision() == 1 && pose.getPosition().x == 4, "Deferred edits did not coalesce");
    pose.setPosition({5, 2, 3});
    tick();
    check(pose.revision() == 2 && pose.getPosition().x == 5, "Consecutive pose change was lost");
    tick();
    pose.setScale({2, 2, 2});
    registry.destroy(entity);
    const auto replacement = registry.create();
    auto& fresh = static_cast<TransformComponent&>(meta->emplace(registry, replacement, Json::object {}));
    tick();
    check(fresh.isDirty() && fresh.getScale() == Vector3::UNIT_SCALE, "Recycled entity inherited a pending pose");
}

int main()
{
    g_runtime_global_context.m_logger_system = std::make_shared<LogSystem>();
    Reflection::TypeMetaRegister::metaRegister();
    const auto* first = ComponentMeta::find("LuaComponent");
    Reflection::TypeMetaRegister::metaRegister();
    check(first && first == ComponentMeta::find("LuaComponent"), "Duplicate registration invalidated metadata");
    checkFields();
    checkFieldDescriptors();
    checkTransformSchedule();
    checkLua();
    Reflection::TypeMetaRegister::metaUnregister();
    check(!ComponentMeta::find("LuaComponent") && !Reflection::TypeMeta::newMetaFromName("MotorComponent").isValid(),
          "Unregistration retained metadata");
    Reflection::TypeMetaRegister::metaRegister();
    checkLua();
    Reflection::TypeMetaRegister::metaUnregister();
    g_runtime_global_context.m_logger_system.reset();
}
