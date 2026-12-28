#pragma once
#include "runtime/core/meta/reflection/reflection.h"


#include <string>
#include <vector>

namespace Piccolo
{
    // Keep the polymorphic payload unconstructed until an entity and its typed storage exist.

    REFLECTION_TYPE(ComponentDefinitionRes)
    CLASS(ComponentDefinitionRes, Fields)
    {
        REFLECTION_BODY(ComponentDefinitionRes);

    public:
        std::string m_type_name;
        std::string m_component;
    };

    REFLECTION_TYPE(ObjectDefinitionRes)
    CLASS(ObjectDefinitionRes, Fields)
    {
        REFLECTION_BODY(ObjectDefinitionRes);

    public:
        std::vector<Json> m_components;
    };

    REFLECTION_TYPE(ObjectInstanceRes)
    CLASS(ObjectInstanceRes, Fields)
    {
        REFLECTION_BODY(ObjectInstanceRes);

    public:
        std::string              m_name;
        std::string              m_definition;

        std::vector<Json> m_instanced_components;
    };
} // namespace Piccolo
