#include "runtime/core/meta/reflection/reflection.h"
#include "runtime/core/meta/reflection/reflection_register.h"
#include "runtime/function/framework/component/component_meta.hpp"

#include "_generated/reflection/all_reflection.h"
#include "_generated/serializer/all_serializer.ipp"

namespace Piccolo
{
    namespace Reflection
    {
        // Shutdown order: the entt component factories go first, then the tuple
        // registry both layers point into. metaRegister() itself is generated
        // (all_reflection.h), and this is the single translation unit that
        // materializes it together with the generated serializer bodies.
        void TypeMetaRegister::metaUnregister()
        {
            ComponentMeta::unregisterAll();
            TypeMetaRegisterinterface::unregisterAll();
        }
    } // namespace Reflection
} // namespace Piccolo
