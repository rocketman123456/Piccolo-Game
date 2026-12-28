#pragma once
#include "sol/sol.hpp"
#include "runtime/function/framework/component/component.h"

namespace Piccolo
{
    REFLECTION_TYPE(LuaComponent)
    CLASS(LuaComponent : public Component, WhiteListFields)
    {
        REFLECTION_BODY(LuaComponent)

    public:
        LuaComponent() = default;

        void postLoadResource(std::weak_ptr<GObject> parent_object) override;

        void tick(float delta_time) override;
        bool hasScriptFile() const { return !m_script_file.empty(); }
        bool hasInteraction() const { return m_interact.valid(); }
        void footstep(const char* side, float gait, bool landed);
        void doorMotion(bool opening);
        bool interact(const std::string& id, bool open);

        template<typename T>
        static void set(std::weak_ptr<GObject> game_object, const char* name, T value);

        template<typename T>
        static T get(std::weak_ptr<GObject> game_object, const char* name);

        static void invoke(std::weak_ptr<GObject> game_object, const char* name);
    protected:
        sol::state m_lua_state;
        META(Enable)
        std::string m_lua_script;
        META(Enable, ReadOnly)
        std::string m_script_file;
        sol::protected_function m_interact;
        sol::protected_function m_footstep;
        sol::protected_function m_door_motion;
    };
} // namespace Piccolo
