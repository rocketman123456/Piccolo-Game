#pragma once
#include "runtime/core/math/quaternion.h"
#include "runtime/core/meta/reflection/reflection.h"

namespace Piccolo
{
    REFLECTION_TYPE(CameraParameter)
    CLASS(CameraParameter, Fields)
    {
        REFLECTION_BODY(CameraParameter);

    public:
        META(Enable, Label="Field of View", Category="Camera", Unit="degrees", Widget="Slider", Min=0, Max=180, Exclusive, Step=0.5)
        float m_fov {50.f};

        virtual ~CameraParameter() {}
    };

    REFLECTION_TYPE(FirstPersonCameraParameter)
    CLASS(FirstPersonCameraParameter : public CameraParameter, Fields)
    {
        REFLECTION_BODY(FirstPersonCameraParameter);

    public:
        META(Enable, Label="Vertical Offset", Category="Camera", Unit="m", Step=0.05)
        float m_vertical_offset {0.6f};
    };

    REFLECTION_TYPE(ThirdPersonCameraParameter)
    CLASS(ThirdPersonCameraParameter : public CameraParameter, WhiteListFields)
    {
        REFLECTION_BODY(ThirdPersonCameraParameter);

    public:
        META(Enable, Label="Horizontal Offset", Category="Camera", Unit="m", Min=0, Step=0.05)
        float m_horizontal_offset {3.f};
        META(Enable, Label="Vertical Offset", Category="Camera", Unit="m", Step=0.05)
        float      m_vertical_offset {2.5f};
        // Radius at the camera target, in world units. Zero restores solid camera collision.
        META(Enable, Label="Occlusion Fade Radius", Category="Camera", Unit="m", Min=0, Step=0.05)
        float m_occlusion_fade_radius {1.f};
        Quaternion m_cursor_pitch;
        Quaternion m_cursor_yaw;
    };

    REFLECTION_TYPE(FreeCameraParameter)
    CLASS(FreeCameraParameter : public CameraParameter, Fields)
    {
        REFLECTION_BODY(FreeCameraParameter);

    public:
        META(Enable, Label="Speed", Category="Camera", Min=0, Step=0.1)
        float m_speed {1.f};
    };

    REFLECTION_TYPE(CameraComponentRes)
    CLASS(CameraComponentRes, Fields)
    {
        REFLECTION_BODY(CameraComponentRes);

    public:
        Reflection::ReflectionPtr<CameraParameter> m_parameter;

        CameraComponentRes() = default;
        CameraComponentRes(const CameraComponentRes& res);

        ~CameraComponentRes();
    };
} // namespace Piccolo
