#pragma once

#include "runtime/function/framework/component/component.h"
#include "runtime/function/render/light.h"

namespace Piccolo
{
    REFLECTION_TYPE(PointLightComponent)
    CLASS(PointLightComponent : public Component, WhiteListFields)
    {
        REFLECTION_BODY(PointLightComponent)
    public:
        static constexpr bool requires_transform = true;

        // RGB radiant flux in watts. Zero disables the light without removing it.
        META(Enable, Label="Flux", Category="Light", Unit="W", Widget="RadiantFlux")
        Vector3 m_flux {100.f, 100.f, 100.f};
        META(Enable, Label="Cast Shadows", Category="Light")
        bool m_cast_shadows {true};

        // Zero keeps shadows independent of the active character.
        META(Enable, Label="Player Shadow Distance", Category="Light", Unit="m", Min=0)
        float m_player_shadow_distance {0.f};

        bool validateResource() const override
        {
            return PointLight::isValidFlux(m_flux) && std::isfinite(m_player_shadow_distance) && m_player_shadow_distance >= 0.f;
        }
        const char* resourceConstraint() const override { return "Flux and player shadow distance must be finite and non-negative"; }
    };
} // namespace Piccolo
