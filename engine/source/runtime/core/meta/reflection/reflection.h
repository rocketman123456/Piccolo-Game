#pragma once
#include "runtime/core/meta/json.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace Piccolo
{

#if defined(__REFLECTION_PARSER__)
// Clang's JSON AST exposes the extra argument as a StringLiteral, but omits the annotation name.
#define META(...) __attribute__((annotate("piccolo", "piccolo:" #__VA_ARGS__)))
#define CLASS(class_name, ...) class META(__VA_ARGS__) class_name
#define STRUCT(struct_name, ...) struct META(__VA_ARGS__) struct_name
#else
#define META(...)
#define CLASS(class_name, ...) class class_name
#define STRUCT(struct_name, ...) struct struct_name
//#define CLASS(class_name,...) class class_name:public Reflection::object
#endif // __REFLECTION_PARSER__

#define REFLECTION_BODY(class_name) \
    friend class Reflection::TypeFieldReflectionOparator::Type##class_name##Operator; \
    friend class Serializer;
    // public: virtual std::string getTypeName() override {return #class_name;}

#define REFLECTION_TYPE(class_name) \
    namespace Reflection \
    { \
        namespace TypeFieldReflectionOparator \
        { \
            class Type##class_name##Operator; \
        } \
    };

#define REGISTER_FIELD_TO_MAP(name, value) TypeMetaRegisterinterface::registerToFieldMap(name, value);
#define REGISTER_Method_TO_MAP(name, value) TypeMetaRegisterinterface::registerToMethodMap(name, value);
#define REGISTER_BASE_CLASS_TO_MAP(name, value) TypeMetaRegisterinterface::registerToClassMap(name, value);
#define REGISTER_ARRAY_TO_MAP(name, value) TypeMetaRegisterinterface::registerToArrayMap(name, value);
#define UNREGISTER_ALL TypeMetaRegisterinterface::unregisterAll();

#define PICCOLO_REFLECTION_NEW(name, ...) Reflection::ReflectionPtr(#name, new name(__VA_ARGS__));
#define PICCOLO_REFLECTION_DELETE(value) \
    if (value) \
    { \
        delete value.operator->(); \
        value.getPtrReference() = nullptr; \
    }
#define PICCOLO_REFLECTION_DEEP_COPY(type, dst_ptr, src_ptr) \
    *static_cast<type*>(dst_ptr) = *static_cast<type*>(src_ptr.getPtr());

#define TypeMetaDef(class_name, ptr) \
    Piccolo::Reflection::ReflectionInstance(Piccolo::Reflection::TypeMeta::newMetaFromName(#class_name), \
                                            (class_name*)ptr)

#define TypeMetaDefPtr(class_name, ptr) \
    new Piccolo::Reflection::ReflectionInstance(Piccolo::Reflection::TypeMeta::newMetaFromName(#class_name), \
                                                (class_name*)ptr)

    template<typename T, typename U, typename = void>
    struct is_safely_castable : std::false_type
    {};

    template<typename T, typename U>
    struct is_safely_castable<T, U, std::void_t<decltype(static_cast<U>(std::declval<T>()))>> : std::true_type
    {};

    namespace Reflection
    {
        class TypeMeta;
        class FieldAccessor;
        class MethodAccessor;
        class ArrayAccessor;
        class ReflectionInstance;
        struct FieldDescriptor;
    } // namespace Reflection
    typedef std::function<void(void*, void*)>      SetFuncion;
    typedef std::function<void*(void*)>            GetFuncion;
    typedef std::function<const char*()>           GetNameFuncion;
    typedef std::function<void(int, void*, void*)> SetArrayFunc;
    typedef std::function<void*(int, void*)>       GetArrayFunc;
    typedef std::function<int(void*)>              GetSizeFunc;
    typedef std::function<bool()>                  GetBoolFunc;
    typedef std::function<void(void*)>             InvokeFunction;
    typedef std::function<const Reflection::FieldDescriptor*()> GetFieldDescriptorFunc;

    typedef std::function<void*(const Json&)>                           ConstructorWithJson;
    typedef std::function<Json(void*)>                                  WriteJsonByName;
    typedef std::function<int(Reflection::ReflectionInstance*&, void*)> GetBaseClassReflectionInstanceListFunc;
    using GetPointee = Reflection::ReflectionInstance (*)(void*);

    typedef std::tuple<SetFuncion,
                       GetFuncion,
                       GetNameFuncion,
                       GetNameFuncion,
                       GetNameFuncion,
                       GetBoolFunc,
                       GetPointee,
                       GetFieldDescriptorFunc>
                                                       FieldFunctionTuple;
    typedef std::tuple<GetNameFuncion, InvokeFunction> MethodFunctionTuple;
    typedef std::tuple<GetBaseClassReflectionInstanceListFunc, ConstructorWithJson, WriteJsonByName> ClassFunctionTuple;
    using SnapshotArray = Json (*)(const void*);
    using ReplaceArray = bool (*)(void*, const Json&, const std::function<bool()>&);
    using ArrayFunctionTuple = std::tuple<SetArrayFunc, GetArrayFunc, GetSizeFunc, GetNameFuncion, GetNameFuncion,
                                          SnapshotArray, ReplaceArray>;

    namespace Reflection
    {
        // Annotation-derived presentation and validation metadata for a reflected field.
        // All const char* members are empty strings (never null) when not annotated.
        struct FieldDescriptor
        {
            const char*        label     {""};
            const char*        category  {""};
            const char*        unit      {""};
            const char*        widget    {""};
            const char*        assetType {""};
            const char*        apply     {""};
            const char*        options   {""}; // NUL-separated labels with a final empty item.
            float              step      {0.f};
            std::optional<float> min     {};
            std::optional<float> max     {};
            bool               readOnly  {false};
            bool               exclusive {false};

            // Range check shared by editors and serialization-time validation.
            bool accepts(float value) const
            {
                return (!min || (exclusive ? value > *min : value >= *min)) &&
                       (!max || (exclusive ? value < *max : value <= *max));
            }
        };

        class TypeMetaRegisterinterface
        {
        public:
            static bool isRegistered(const std::string& name);

            static void registerToClassMap(const char* name, ClassFunctionTuple* value);
            static void registerToFieldMap(const char* name, FieldFunctionTuple* value);

            static void registerToMethodMap(const char* name, MethodFunctionTuple* value);
            static void registerToArrayMap(const char* name, ArrayFunctionTuple* value);

            static void unregisterAll();
        };
        class TypeMeta
        {
            friend class FieldAccessor;
            friend class ArrayAccessor;
            friend class TypeMetaRegisterinterface;

        public:
            TypeMeta();

            static TypeMeta newMetaFromName(std::string type_name);

            static bool               newArrayAccessorFromName(std::string array_type_name, ArrayAccessor& accessor);
            static ReflectionInstance newFromNameAndJson(std::string type_name, const Json& json_context);
            static Json               writeByName(std::string type_name, void* instance);

            std::string getTypeName() const;

            const std::vector<FieldAccessor>&  fields() const { return m_fields; }
            const std::vector<MethodAccessor>& methods() const { return m_methods; }

            int getFieldsList(FieldAccessor*& out_list);
            int getMethodsList(MethodAccessor*& out_list);

            int getBaseClassReflectionInstanceList(ReflectionInstance*& out_list, void* instance) const;

            FieldAccessor  getFieldByName(const char* name) const;
            MethodAccessor getMethodByName(const char* name) const;

            bool isValid() const { return m_is_valid; }

        private:
            TypeMeta(std::string type_name);

        private:
            std::vector<FieldAccessor>  m_fields;
            std::vector<MethodAccessor> m_methods;
            std::string                 m_type_name;

            bool m_is_valid;
        };

        class FieldAccessor
        {
            friend class TypeMeta;

        public:
            FieldAccessor();

            bool  isValid() const { return m_functions != nullptr; }
            void* get(void* instance) const;
            void  set(void* instance, void* value) const;

            TypeMeta getOwnerTypeMeta() const;

            /**
             * param: TypeMeta out_type
             *        a reference of TypeMeta
             *
             * return: bool value
             *        true: it's a reflection type
             *        false: it's not a reflection type
             */
            bool        getTypeMeta(TypeMeta& field_type) const;
            const char* getFieldName() const;
            const char* getFieldTypeName() const;
            bool        isArrayType() const;
            bool        isReflectionPtr() const;
            ReflectionInstance getPointee(void* instance) const;

            // Stable annotation-derived metadata; the default descriptor is returned
            // when a field was registered without descriptor data (e.g. hand-written).
            const FieldDescriptor& descriptor() const;

        private:
            FieldAccessor(FieldFunctionTuple* functions);

        private:
            FieldFunctionTuple* m_functions;
            const char*         m_field_name;
            const char*         m_field_type_name;
        };
        class MethodAccessor
        {
            friend class TypeMeta;

        public:
            MethodAccessor();

            bool isValid() const { return m_functions != nullptr; }
            void invoke(void* instance) const;

            const char* getMethodName() const;

        private:
            MethodAccessor(MethodFunctionTuple* functions);

        private:
            MethodFunctionTuple* m_functions;
            const char*          m_method_name;
        };
        class ArrayAccessor
        {
            friend class TypeMeta;

        public:
            ArrayAccessor();
            const char* getArrayTypeName() const;
            const char* getElementTypeName() const;
            void        set(int index, void* instance, void* element_value) const;

            void* get(int index, void* instance) const;
            int   getSize(void* instance) const;
            bool editable() const { return m_func && std::get<5>(*m_func); }
            Json snapshot(const void* instance) const { return std::get<5>(*m_func)(instance); }
            bool replace(void* instance, const Json& next, const std::function<bool()>& apply) const
            {
                return std::get<6>(*m_func)(instance, next, apply);
            }

        private:
            ArrayAccessor(ArrayFunctionTuple* array_func);

        private:
            ArrayFunctionTuple* m_func;
            const char*         m_array_type_name;
            const char*         m_element_type_name;
        };

        class ReflectionInstance
        {
        public:
            ReflectionInstance(TypeMeta meta, void* instance) : m_meta(std::move(meta)), m_instance(instance) {}
            ReflectionInstance() : m_meta(), m_instance(nullptr) {}

        public:
            TypeMeta m_meta;
            void*    m_instance;
        };

        template<typename T>
        class ReflectionPtr
        {
            template<typename U>
            friend class ReflectionPtr;

        public:
            ReflectionPtr(std::string type_name, T* instance) : m_type_name(type_name), m_instance(instance) {}
            ReflectionPtr() : m_type_name(), m_instance(nullptr) {}

            ReflectionPtr(const ReflectionPtr& dest) : m_type_name(dest.m_type_name), m_instance(dest.m_instance) {}

            template<typename U /*, typename = typename std::enable_if<std::is_safely_castable<T*, U*>::value>::type */>
            ReflectionPtr<T>& operator=(const ReflectionPtr<U>& dest)
            {
                if (this == static_cast<void*>(&dest))
                {
                    return *this;
                }
                m_type_name = dest.m_type_name;
                m_instance  = static_cast<T*>(dest.m_instance);
                return *this;
            }

            template<typename U /*, typename = typename std::enable_if<std::is_safely_castable<T*, U*>::value>::type*/>
            ReflectionPtr<T>& operator=(ReflectionPtr<U>&& dest)
            {
                if (this == static_cast<void*>(&dest))
                {
                    return *this;
                }
                m_type_name = dest.m_type_name;
                m_instance  = static_cast<T*>(dest.m_instance);
                return *this;
            }

            ReflectionPtr<T>& operator=(const ReflectionPtr<T>& dest)
            {
                if (this == &dest)
                {
                    return *this;
                }
                m_type_name = dest.m_type_name;
                m_instance  = dest.m_instance;
                return *this;
            }

            ReflectionPtr<T>& operator=(ReflectionPtr<T>&& dest)
            {
                if (this == &dest)
                {
                    return *this;
                }
                m_type_name = dest.m_type_name;
                m_instance  = dest.m_instance;
                return *this;
            }

            std::string getTypeName() const { return m_type_name; }

            void setTypeName(std::string name) { m_type_name = name; }

            bool operator==(const T* ptr) const { return (m_instance == ptr); }

            bool operator!=(const T* ptr) const { return (m_instance != ptr); }

            bool operator==(const ReflectionPtr<T>& rhs_ptr) const { return (m_instance == rhs_ptr.m_instance); }

            bool operator!=(const ReflectionPtr<T>& rhs_ptr) const { return (m_instance != rhs_ptr.m_instance); }

            template<
                typename T1 /*, typename = typename std::enable_if<std::is_safely_castable<T*, T1*>::value>::type*/>
            explicit operator T1*()
            {
                return static_cast<T1*>(m_instance);
            }

            template<
                typename T1 /*, typename = typename std::enable_if<std::is_safely_castable<T*, T1*>::value>::type*/>
            operator ReflectionPtr<T1>()
            {
                return ReflectionPtr<T1>(m_type_name, (T1*)(m_instance));
            }

            template<
                typename T1 /*, typename = typename std::enable_if<std::is_safely_castable<T*, T1*>::value>::type*/>
            explicit operator const T1*() const
            {
                return static_cast<T1*>(m_instance);
            }

            template<
                typename T1 /*, typename = typename std::enable_if<std::is_safely_castable<T*, T1*>::value>::type*/>
            operator const ReflectionPtr<T1>() const
            {
                return ReflectionPtr<T1>(m_type_name, (T1*)(m_instance));
            }

            T* operator->() { return m_instance; }

            T* operator->() const { return m_instance; }

            T& operator*() { return *(m_instance); }

            T* getPtr() { return m_instance; }

            T* getPtr() const { return m_instance; }

            const T& operator*() const { return *(static_cast<const T*>(m_instance)); }

            T*& getPtrReference() { return m_instance; }

            operator bool() const { return (m_instance != nullptr); }

        private:
            std::string m_type_name {""};
            typedef T   m_type;
            T*          m_instance {nullptr};
        };

        // The generated field operator knows the exact pointer wrapper type.
        // Clients borrow the concrete object only for the lifetime of its owner.
        template<typename Field>
        struct PointeeAccessor
        {
            static constexpr GetPointee get = nullptr;
        };

        template<typename T>
        struct PointeeAccessor<ReflectionPtr<T>>
        {
            static ReflectionInstance get(void* field)
            {
                const auto& ptr = *static_cast<ReflectionPtr<T>*>(field);
                if (!ptr)
                    return {};
                void* value = ptr.getPtr();
                if constexpr (std::is_polymorphic_v<T>)
                    value = dynamic_cast<void*>(ptr.getPtr());
                return {TypeMeta::newMetaFromName(ptr.getTypeName()), value};
            }
        };

    } // namespace Reflection

} // namespace Piccolo
