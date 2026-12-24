#pragma once

#include "runtime/function/framework/component/component.h"

namespace Piccolo
{
    // Entities without this component are shared by both sides of the level.
    REFLECTION_TYPE(WorldLayerComponent)
    CLASS(WorldLayerComponent : public Component, WhiteListFields)
    {
        REFLECTION_BODY(WorldLayerComponent)
    public:
        META(Enable)
        bool m_alternate {false};
    };
} // namespace Piccolo
