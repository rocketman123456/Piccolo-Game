#include "runtime/function/framework/component/lua/lua_component.h"
#include "game_state.h"

#include "runtime/core/base/macro.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/framework/world/world_manager.h"

#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/audio/audio_source_component.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <cmath>
#include <string_view>

namespace Piccolo
{
    namespace
    {
        struct Member
        {
            Reflection::TypeMeta owner_type;
            void*                owner {nullptr};
            std::string          name;
        };

        // Resolve only the owner. The last segment may name either a field or a method.
        Member resolveMember(const std::shared_ptr<GObject>& object, const char* path)
        {
            if (!object || !path)
                return {};

            std::string_view remaining(path);
            size_t dot = remaining.find('.');
            if (dot == 0 || dot == std::string_view::npos)
                return {};

            const std::string type(remaining.substr(0, dot));
            auto* component = object->findComponent(type);
            if (!component)
                return {};

            void* owner = dynamic_cast<void*>(component);
            auto  meta  = Reflection::TypeMeta::newMetaFromName(type);
            for (;;)
            {
                remaining.remove_prefix(dot + 1);
                dot = remaining.find('.');
                std::string name(remaining.substr(0, dot));
                if (name.empty())
                    return {};
                if (dot == std::string_view::npos)
                    return {std::move(meta), owner, std::move(name)};

                const auto field = meta.getFieldByName(name.c_str());
                if (field.isReflectionPtr())
                {
                    auto target = field.getPointee(owner);
                    if (!target.m_instance || !target.m_meta.isValid())
                        return {};
                    owner = target.m_instance;
                    meta = std::move(target.m_meta);
                }
                else
                {
                    owner = field.get(owner);
                    if (!owner || !field.getTypeMeta(meta))
                        return {};
                }
            }
        }

        template<typename T>
        T* resolveField(const std::shared_ptr<GObject>& object, const char* path, const T* candidate = nullptr)
        {
            static_assert(std::is_same_v<T, float> || std::is_same_v<T, bool>);
            constexpr std::string_view expected = std::is_same_v<T, float> ? "float" : "bool";
            auto member = resolveMember(object, path);
            const auto field = member.owner_type.getFieldByName(member.name.c_str());
            if (expected != field.getFieldTypeName())
                return nullptr;
            if (candidate && (!std::isfinite(*candidate) || field.descriptor().readOnly ||
                              !field.descriptor().accepts(static_cast<float>(*candidate))))
                return nullptr;
            return static_cast<T*>(field.get(member.owner));
        }

        void reportInvalidMember(const char* path)
        {
            if (g_runtime_global_context.m_logger_system)
                LOG_WARN("Unknown Lua member, incompatible type or rejected value: '{}'", path ? path : "");
        }
    } // namespace

    template<typename T>
    void LuaComponent::set(std::weak_ptr<GObject> game_object, const char* name, T value)
    {
        auto object = game_object.lock();
        if (auto* target = resolveField<T>(object, name, &value))
            object->setScriptField(*target, value);
        else
            reportInvalidMember(name);
    }

    template<typename T>
    T LuaComponent::get(std::weak_ptr<GObject> game_object, const char* name)
    {
        auto object = game_object.lock();
        if (const auto* target = resolveField<T>(object, name))
            return *target;
        reportInvalidMember(name);
        return T {};
    }

    void LuaComponent::invoke(std::weak_ptr<GObject> game_object, const char* name)
    {
        auto object = game_object.lock();
        auto member = resolveMember(object, name);
        const auto method = member.owner_type.getMethodByName(member.name.c_str());
        if (method.isValid())
            method.invoke(member.owner);
        else
            reportInvalidMember(name);
    }

    void LuaComponent::postLoadResource(std::weak_ptr<GObject> parent_object)
    {
        m_parent_object = parent_object;
        m_lua_state.open_libraries(sol::lib::base);
        bindLuaGameState(m_lua_state);
        m_lua_state.set_function("set_float", &LuaComponent::set<float>);
        m_lua_state.set_function("get_float", &LuaComponent::get<float>);
        m_lua_state.set_function("set_bool", &LuaComponent::set<bool>);
        m_lua_state.set_function("get_bool", &LuaComponent::get<bool>);
        m_lua_state.set_function("invoke", &LuaComponent::invoke);
        m_lua_state["GameObject"] = m_parent_object;
        m_lua_state.set_function("set_animation_parameter", [parent_object](const std::string& name, float value) {
            const auto object = parent_object.lock();
            auto* player = object ? object->tryGetComponent(AnimationComponent) : nullptr;
            return player && player->setParameter(name, value);
        });
        if (m_script_file.empty())
            return;
        m_lua_state.open_libraries(sol::lib::math);
        m_lua_state.set_function("play_clip", [parent_object](const std::string& path) {
            const auto object = parent_object.lock();
            auto* source = object ? object->tryGetComponent(AudioSourceComponent) : nullptr;
            return source && source->playClip(path);
        });
        const auto file = g_runtime_global_context.m_asset_manager->getFullPath(m_script_file);
        auto result = m_lua_state.safe_script_file(file.string(), sol::script_pass_on_error);
        if (!result.valid())
        {
            sol::error error = result;
            LOG_ERROR("Cannot load {} ({})", m_script_file, error.what());
            return;
        }
        if (m_lua_state["on_interact"].get_type() == sol::type::function)
            m_interact = m_lua_state["on_interact"];
        if (m_lua_state["on_footstep"].get_type() == sol::type::function)
            m_footstep = m_lua_state["on_footstep"];
        if (m_lua_state["on_door_motion"].get_type() == sol::type::function)
            m_door_motion = m_lua_state["on_door_motion"];
        if (!m_interact.valid() && !m_footstep.valid() && !m_door_motion.valid())
            LOG_ERROR("Missing on_interact, on_footstep or on_door_motion in {}", m_script_file);
    }

    void LuaComponent::doorMotion(bool opening)
    {
        if (!m_door_motion.valid()) return;
        auto result = m_door_motion(opening);
        if (!result.valid())
        {
            sol::error error = result;
            LOG_ERROR("Door callback failed in {} ({})", m_script_file, error.what());
        }
    }

    void LuaComponent::footstep(const char* side, float gait, bool landed)
    {
        if (!m_footstep.valid())
            return;
        auto result = m_footstep(side, gait, landed);
        if (!result.valid())
        {
            sol::error error = result;
            LOG_ERROR("Footstep failed in {} ({})", m_script_file, error.what());
        }
    }

    bool LuaComponent::interact(const std::string& id, bool open)
    {
        if (!m_interact.valid())
            return open;
        auto result = m_interact(id, open);
        if (!result.valid())
        {
            sol::error error = result;
            LOG_ERROR("Interaction failed in {} ({})", m_script_file, error.what());
            return open;
        }
        if (result.get_type() == sol::type::string)
        {
            const auto key = result.get<std::string>();
            const auto& world = g_runtime_global_context.m_world_manager;
            if (!world || !world->requestRoute(key))
                LOG_WARN("Rejected route '{}' from {}",key,m_script_file);
        }
        return result.get_type() == sol::type::boolean ? result.get<bool>() : open;
    }

    void LuaComponent::tick(float)
    {
        if (!m_lua_script.empty())
        {
            auto result = m_lua_state.safe_script(m_lua_script, sol::script_pass_on_error);
            if (!result.valid())
            {
                sol::error error = result;
                LOG_ERROR("Inline Lua failed: {}", error.what());
            }
        }
    }
} // namespace Piccolo
