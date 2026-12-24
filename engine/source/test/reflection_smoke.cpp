#include "runtime/core/base/macro.h"
#include "runtime/core/meta/meta_example.h"
#include "runtime/core/meta/reflection/reflection_register.h"
#include "_generated/serializer/all_serializer.h"
#include "runtime/engine.h"
#include "runtime/function/framework/component/camera/camera_component.h"
#include "runtime/function/framework/component/component_meta.h"
#include "runtime/function/framework/component/lua/lua_component.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/resource/res_type/global/global_rendering.h"

#include <entt/core/hashed_string.hpp>
#include <entt/meta/resolve.hpp>

#include <stdexcept>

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
