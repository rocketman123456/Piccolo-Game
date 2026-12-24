#pragma once
#include "runtime/core/meta/reflection/reflection.h"

#include "runtime/core/math/vector3.h"

#include "runtime/resource/res_type/common/object.h"

namespace Piccolo
{
    REFLECTION_TYPE(ProximityRes)
    CLASS(ProximityRes, Fields)
    {
        REFLECTION_BODY(ProximityRes);
    public:
        Vector3 m_center;
        float m_radius {1.8f};
        std::string m_id;
        std::string m_prompt;
        std::string m_alternate_prompt;
        bool m_alternate_only {false};
        std::string m_target;
        Vector3 m_offset;
        float m_duration {0.45f};
        float m_auto_close_delay {3.f};
        std::string m_reverse_prompt;
        Vector3 m_clearance;
        std::string m_blocked_prompt;
    };

    REFLECTION_TYPE(LevelRes)
    CLASS(LevelRes, Fields)
    {
        REFLECTION_BODY(LevelRes);

    public:
        Vector3     m_gravity {0.f, 0.f, -9.8f};
        std::string m_character_name;
        std::string m_story_url;
        std::string m_time_of_day;

        std::vector<ObjectInstanceRes> m_objects;
        std::vector<ProximityRes> m_triggers;
    };
} // namespace Piccolo