#include "reflection.h"

#include <algorithm>
#include <cstring>
#include <map>

namespace Piccolo::Reflection
{
    namespace
    {
        constexpr const char* k_unknown_type = "UnknownType";
        constexpr const char* k_unknown      = "Unknown";

        const FieldDescriptor k_default_descriptor {};

        // Global registration state: the maps own the tuples, accessors borrow
        // raw pointers into them. class_map/array_map keep the first
        // registration while the field/method multimaps would append duplicates
        // if a type registered twice; generated code registers each type once.
        std::map<std::string, std::unique_ptr<ClassFunctionTuple>>       class_map;
        std::multimap<std::string, std::unique_ptr<FieldFunctionTuple>>  field_map;
        std::multimap<std::string, std::unique_ptr<MethodFunctionTuple>> method_map;
        std::map<std::string, std::unique_ptr<ArrayFunctionTuple>>       array_map;
    } // namespace

    bool TypeMetaRegisterinterface::isRegistered(const std::string& name) { return class_map.count(name) != 0; }

    void TypeMetaRegisterinterface::registerToFieldMap(const char* name, FieldFunctionTuple* value)
    {
        field_map.emplace(name, std::unique_ptr<FieldFunctionTuple>(value));
    }

    void TypeMetaRegisterinterface::registerToMethodMap(const char* name, MethodFunctionTuple* value)
    {
        method_map.emplace(name, std::unique_ptr<MethodFunctionTuple>(value));
    }

    void TypeMetaRegisterinterface::registerToArrayMap(const char* name, ArrayFunctionTuple* value)
    {
        array_map.try_emplace(name, std::unique_ptr<ArrayFunctionTuple>(value));
    }

    void TypeMetaRegisterinterface::registerToClassMap(const char* name, ClassFunctionTuple* value)
    {
        class_map.try_emplace(name, std::unique_ptr<ClassFunctionTuple>(value));
    }

    void TypeMetaRegisterinterface::unregisterAll()
    {
        field_map.clear();
        method_map.clear();
        class_map.clear();
        array_map.clear();
    }

    TypeMeta::TypeMeta(std::string type_name) :
        m_type_name(std::move(type_name)), m_is_valid(TypeMetaRegisterinterface::isRegistered(m_type_name))
    {
        auto [field, fields_end] = field_map.equal_range(m_type_name);
        for (; field != fields_end; ++field)
            m_fields.push_back(FieldAccessor(field->second.get()));

        auto [method, methods_end] = method_map.equal_range(m_type_name);
        for (; method != methods_end; ++method)
            m_methods.push_back(MethodAccessor(method->second.get()));
    }

    TypeMeta::TypeMeta() : m_type_name(k_unknown_type), m_is_valid(false) {}

    TypeMeta TypeMeta::newMetaFromName(std::string type_name) { return TypeMeta(std::move(type_name)); }

    bool TypeMeta::newArrayAccessorFromName(std::string array_type_name, ArrayAccessor& accessor)
    {
        auto iter = array_map.find(array_type_name);
        if (iter == array_map.end())
        {
            accessor = ArrayAccessor();
            return false;
        }
        accessor = ArrayAccessor(iter->second.get());
        return true;
    }

    // Unknown type names yield an invalid instance rather than an error;
    // callers tell the two apart through m_meta.isValid().
    ReflectionInstance TypeMeta::newFromNameAndJson(std::string type_name, const Json& json_context)
    {
        auto iter = class_map.find(type_name);
        if (iter == class_map.end())
            return {};
        return {TypeMeta(std::move(type_name)), std::get<1>(*iter->second)(json_context)};
    }

    // Unknown names and null instances write an empty (null) Json.
    Json TypeMeta::writeByName(std::string type_name, void* instance)
    {
        auto iter = class_map.find(type_name);
        if (iter == class_map.end() || !instance)
            return {};
        return std::get<2>(*iter->second)(instance);
    }

    std::string TypeMeta::getTypeName() const { return m_type_name; }

    // The caller owns the returned array and must delete[] it.
    int TypeMeta::getFieldsList(FieldAccessor*& out_list)
    {
        out_list = new FieldAccessor[m_fields.size()];
        std::copy(m_fields.begin(), m_fields.end(), out_list);
        return static_cast<int>(m_fields.size());
    }

    // The caller owns the returned array and must delete[] it.
    int TypeMeta::getMethodsList(MethodAccessor*& out_list)
    {
        out_list = new MethodAccessor[m_methods.size()];
        std::copy(m_methods.begin(), m_methods.end(), out_list);
        return static_cast<int>(m_methods.size());
    }

    int TypeMeta::getBaseClassReflectionInstanceList(ReflectionInstance*& out_list, void* instance) const
    {
        out_list = nullptr;
        auto iter = class_map.find(m_type_name);
        if (iter == class_map.end() || !instance)
            return 0;
        return std::get<0>(*iter->second)(out_list, instance);
    }

    FieldAccessor TypeMeta::getFieldByName(const char* name) const
    {
        for (const auto& field : m_fields)
            if (name && std::strcmp(field.getFieldName(), name) == 0)
                return field;
        return {};
    }

    MethodAccessor TypeMeta::getMethodByName(const char* name) const
    {
        for (const auto& method : m_methods)
            if (name && std::strcmp(method.getMethodName(), name) == 0)
                return method;
        return {};
    }

    FieldAccessor::FieldAccessor() : FieldAccessor(nullptr) {}

    FieldAccessor::FieldAccessor(FieldFunctionTuple* functions) :
        m_functions(functions),
        m_field_name(functions ? std::get<3>(*functions)() : k_unknown),
        m_field_type_name(functions ? std::get<4>(*functions)() : k_unknown_type)
    {}

    void* FieldAccessor::get(void* instance) const
    {
        return m_functions && instance ? std::get<1>(*m_functions)(instance) : nullptr;
    }

    void FieldAccessor::set(void* instance, void* value) const
    {
        if (m_functions && instance && value)
            std::get<0>(*m_functions)(instance, value);
    }

    TypeMeta FieldAccessor::getOwnerTypeMeta() const
    {
        return m_functions ? TypeMeta(std::get<2>(*m_functions)()) : TypeMeta();
    }

    bool FieldAccessor::getTypeMeta(TypeMeta& field_type) const
    {
        field_type = TypeMeta(m_field_type_name);
        return field_type.isValid();
    }

    const char* FieldAccessor::getFieldName() const { return m_field_name; }
    const char* FieldAccessor::getFieldTypeName() const { return m_field_type_name; }
    bool FieldAccessor::isArrayType() const { return m_functions && std::get<5>(*m_functions)(); }
    bool FieldAccessor::isReflectionPtr() const { return m_functions && std::get<6>(*m_functions); }

    const FieldDescriptor& FieldAccessor::descriptor() const
    {
        if (!m_functions)
            return k_default_descriptor;
        const auto& access = std::get<7>(*m_functions);
        const auto* spec   = access ? access() : nullptr;
        return spec ? *spec : k_default_descriptor;
    }

    ReflectionInstance FieldAccessor::getPointee(void* instance) const
    {
        if (isReflectionPtr())
            if (auto* field = get(instance))
                return std::get<6>(*m_functions)(field);
        return {};
    }

    MethodAccessor::MethodAccessor() : MethodAccessor(nullptr) {}

    MethodAccessor::MethodAccessor(MethodFunctionTuple* functions) :
        m_functions(functions), m_method_name(functions ? std::get<0>(*functions)() : k_unknown)
    {}

    const char* MethodAccessor::getMethodName() const { return m_method_name; }

    void MethodAccessor::invoke(void* instance) const
    {
        if (m_functions && instance)
            std::get<1>(*m_functions)(instance);
    }

    ArrayAccessor::ArrayAccessor() : ArrayAccessor(nullptr) {}

    ArrayAccessor::ArrayAccessor(ArrayFunctionTuple* functions) :
        m_func(functions),
        m_array_type_name(functions ? std::get<3>(*functions)() : k_unknown_type),
        m_element_type_name(functions ? std::get<4>(*functions)() : k_unknown_type)
    {}

    const char* ArrayAccessor::getArrayTypeName() const { return m_array_type_name; }
    const char* ArrayAccessor::getElementTypeName() const { return m_element_type_name; }

    void ArrayAccessor::set(int index, void* instance, void* element_value) const
    {
        if (element_value && index >= 0 && index < getSize(instance))
            std::get<0>(*m_func)(index, instance, element_value);
    }

    void* ArrayAccessor::get(int index, void* instance) const
    {
        if (index < 0 || index >= getSize(instance))
            return nullptr;
        return std::get<1>(*m_func)(index, instance);
    }

    int ArrayAccessor::getSize(void* instance) const
    {
        return m_func && instance ? std::get<2>(*m_func)(instance) : 0;
    }
} // namespace Piccolo::Reflection
