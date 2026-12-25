#pragma once
#include "runtime/core/meta/json.h"
#include "runtime/core/meta/reflection/reflection.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace Piccolo
{
    class SerializationError : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    template<typename...>
    inline constexpr bool always_false = false;

    class Serializer
    {
        template<typename T>
        static T* readNew(const Json& value)
        {
            auto object = std::make_unique<T>();
            read(value, *object);
            return object.release();
        }

        // Generated alongside the reflected types, without converting an unchecked void*.
        template<typename Base>
        static Base* readDerived(const std::string& name, const Json& value);

        template<typename T>
        static void readField(const Json& object, const char* field, T& value)
        {
            const auto& fields = object.object_items();
            const auto it = fields.find(field);
            if (it == fields.end())
                return; // Missing fields retain their defaults.
            try
            {
                read(it->second, value);
            }
            catch (const SerializationError& error)
            {
                throw SerializationError(std::string(field) + " -> " + error.what());
            }
        }

    public:
        // Generated specializations use immutable descriptors, even before registry startup.
        template<typename T>
        static bool validFields(const T& instance);

        template<typename T>
        static Json writePointer(T* instance)
        {
            return Json::object {{"$typeName", Json {"*"}}, {"$context", Serializer::write(*instance)}};
        }

        template<typename T>
        static T*& readPointer(const Json& json_context, T*& instance)
        {
            if (instance)
                throw SerializationError("Cannot overwrite an initialized pointer");
            const auto& type_name = json_context["$typeName"].string_value();
            if (type_name == "*")
                instance = readNew<T>(json_context["$context"]);
            else if constexpr (std::is_class_v<T>)
                instance = readDerived<T>(type_name, json_context["$context"]);
            else
                throw SerializationError("Expected a plain pointer");
            return instance;
        }

        template<typename T>
        static Json write(const Reflection::ReflectionPtr<T>& instance)
        {
            if (!instance)
                return {};
            T*          instance_ptr = static_cast<T*>(instance.operator->());
            std::string type_name    = instance.getTypeName();
            return Json::object {{"$typeName", Json(type_name)},
                                  {"$context", Reflection::TypeMeta::writeByName(type_name, instance_ptr)}};
        }

        template<typename T>
        static T*& read(const Json& json_context, Reflection::ReflectionPtr<T>& instance)
        {
            if (json_context.is_null() && !instance)
                return instance.getPtrReference();
            const auto& type_name = json_context["$typeName"].string_value();
            if (type_name.empty() || type_name == "*")
                throw SerializationError("Expected a reflected type name");
            readPointer(json_context, instance.getPtrReference());
            instance.setTypeName(type_name);
            return instance.getPtrReference();
        }

        template<typename T>
        static std::vector<T>& read(const Json& value, std::vector<T>& output)
        {
            if (!value.is_array())
                throw SerializationError("Expected an array");
            const auto& items = value.array_items();
            output.resize(items.size());
            size_t index = 0;
            try
            {
                for (; index < items.size(); ++index)
                    read(items[index], output[index]);
            }
            catch (const SerializationError& error)
            {
                throw SerializationError("[" + std::to_string(index) + "] -> " + error.what());
            }
            return output;
        }

        template<typename T>
        static Json write(const T& instance)
        {

            if constexpr (std::is_pointer<T>::value)
            {
                return writePointer((T)instance);
            }
            else
            {
                static_assert(always_false<T>, "Serializer::write<T> has not been implemented yet!");
                return Json();
            }
        }

        template<typename T>
        static T& read(const Json& json_context, T& instance)
        {
            if constexpr (std::is_pointer<T>::value)
            {
                return readPointer(json_context, instance);
            }
            else
            {
                static_assert(always_false<T>, "Serializer::read<T> has not been implemented yet!");
                return instance;
            }
        }
    };

    // Decode a complete candidate before swapping: copying or reallocating owning shape records
    // can invalidate their reflection pointers. Pointer-only arrays cannot own an edit snapshot.
    template<typename T>
    struct ArrayEdits
    {
        static Json snapshot(const void* storage)
        {
            const auto& values = *static_cast<const std::vector<T>*>(storage);
            Json::array result;
            result.reserve(values.size());
            for (const auto& value : values)
                result.push_back(Serializer::write(value));
            return result;
        }
        static bool replace(void* storage, const Json& next, const std::function<bool()>& apply)
        {
            std::vector<T> candidate;
            Serializer::read(next, candidate);
            auto& values = *static_cast<std::vector<T>*>(storage);
            values.swap(candidate);
            if (apply())
                return true;
            values.swap(candidate);
            return false;
        }
    };

    template<typename T>
    struct ArrayEdits<T*>
    {
        static constexpr SnapshotArray snapshot = nullptr;
        static constexpr ReplaceArray replace = nullptr;
    };

    template<typename T>
    struct ArrayEdits<Reflection::ReflectionPtr<T>> : ArrayEdits<T*> {};

    // Preserve type-tagged payloads in resource records. The ECS decodes them in place.
    template<>
    inline Json Serializer::write(const Json& value) { return value; }

    template<>
    inline Json& Serializer::read(const Json& value, Json& out) { return out = value; }

    // implementation of base types
    template<>
    Json Serializer::write(const char& instance);
    template<>
    char& Serializer::read(const Json& json_context, char& instance);

    template<>
    Json Serializer::write(const int& instance);
    template<>
    int& Serializer::read(const Json& json_context, int& instance);

    template<>
    Json Serializer::write(const unsigned int& instance);
    template<>
    unsigned int& Serializer::read(const Json& json_context, unsigned int& instance);

    template<>
    Json Serializer::write(const float& instance);
    template<>
    float& Serializer::read(const Json& json_context, float& instance);

    template<>
    Json Serializer::write(const double& instance);
    template<>
    double& Serializer::read(const Json& json_context, double& instance);

    template<>
    Json Serializer::write(const bool& instance);
    template<>
    bool& Serializer::read(const Json& json_context, bool& instance);

    template<>
    Json Serializer::write(const std::string& instance);
    template<>
    std::string& Serializer::read(const Json& json_context, std::string& instance);
} // namespace Piccolo
