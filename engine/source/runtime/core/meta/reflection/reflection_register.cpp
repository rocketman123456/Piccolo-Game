#include <assert.h>

#include "runtime/core/meta/json.h"
#include "runtime/core/meta/reflection/reflection.h"
#include "runtime/core/meta/reflection/reflection_register.h"
#include "runtime/core/meta/serializer/serializer.h"
#include "runtime/function/framework/component/component_meta.hpp"

#include "_generated/reflection/all_reflection.h"
#include "_generated/serializer/all_serializer.ipp"

namespace Piccolo
{
    namespace Reflection
    {
        void TypeMetaRegister::metaUnregister()
        {
            ComponentMeta::unregisterAll();
            TypeMetaRegisterinterface::unregisterAll();
        }
    } // namespace Reflection
} // namespace Piccolo
