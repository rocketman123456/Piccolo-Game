#include "serializer.h"
#include <cmath>
#include <limits>

namespace Piccolo
{
    // Shared by every arithmetic overload: values must be finite, inside the
    // target type's range, and integral when the target is integral. This is
    // the single funnel that rejects NaN/inf and truncating conversions, so
    // asset files cannot smuggle out-of-range numbers into engine state.
    template<typename T>
    static T readNumber(const Json& value)
    {
        const double number = value.number_value();
        if (!value.is_number() || !std::isfinite(number) || number < std::numeric_limits<T>::lowest() ||
            number > std::numeric_limits<T>::max())
            throw SerializationError("Expected a finite number in range");
        if constexpr (std::is_integral_v<T>)
            if (number != std::trunc(number))
                throw SerializationError("Expected an integer");
        return static_cast<T>(number);
    }

    template<>
    Json Serializer::write(const char& instance)
    {
        return Json(instance);
    }
    template<>
    char& Serializer::read(const Json& json_context, char& instance)
    {
        return instance = readNumber<char>(json_context);
    }

    template<>
    Json Serializer::write(const int& instance)
    {
        return Json(instance);
    }
    template<>
    int& Serializer::read(const Json& json_context, int& instance)
    {
        return instance = readNumber<int>(json_context);
    }

    template<>
    Json Serializer::write(const unsigned int& instance)
    {
        return Json(static_cast<double>(instance));
    }
    template<>
    unsigned int& Serializer::read(const Json& json_context, unsigned int& instance)
    {
        return instance = readNumber<unsigned int>(json_context);
    }

    template<>
    Json Serializer::write(const float& instance)
    {
        return Json(instance);
    }
    template<>
    float& Serializer::read(const Json& json_context, float& instance)
    {
        return instance = readNumber<float>(json_context);
    }

    template<>
    Json Serializer::write(const double& instance)
    {
        return Json(instance);
    }
    template<>
    double& Serializer::read(const Json& json_context, double& instance)
    {
        return instance = readNumber<double>(json_context);
    }

    template<>
    Json Serializer::write(const bool& instance)
    {
        return Json(instance);
    }
    template<>
    bool& Serializer::read(const Json& json_context, bool& instance)
    {
        if (!json_context.is_bool())
            throw SerializationError("Expected a boolean");
        return instance = json_context.bool_value();
    }

    template<>
    Json Serializer::write(const std::string& instance)
    {
        return Json(instance);
    }
    template<>
    std::string& Serializer::read(const Json& json_context, std::string& instance)
    {
        if (!json_context.is_string())
            throw SerializationError("Expected a string");
        return instance = json_context.string_value();
    }
} // namespace Piccolo
