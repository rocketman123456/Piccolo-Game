#include "common/precompiled.h"

#include "generator/generator.h"
#include "language_types/class.h"
#include <cmath>
#include <iomanip>
#include <limits>

namespace Generator
{
    void GeneratorInterface::prepareStatus(std::string path)
    {
        if (!fs::exists(path))
        {
            fs::create_directories(path);
        }
    }
    void GeneratorInterface::genClassRenderData(std::shared_ptr<Class> class_temp, Mustache::data& class_def)
    {
        class_def.set("class_name", class_temp->getClassName());
        class_def.set("class_base_class_size", std::to_string(class_temp->m_base_classes.size()));
        class_def.set("class_need_register", true);

        if (class_temp->m_base_classes.size() > 0)
        {
            Mustache::data class_base_class_defines(Mustache::data::type::list);
            class_def.set("class_has_base", true);
            for (int index = 0; index < class_temp->m_base_classes.size(); ++index)
            {
                Mustache::data class_base_class_def;
                class_base_class_def.set("class_base_class_name", class_temp->m_base_classes[index]);
                class_base_class_def.set("class_base_class_index", std::to_string(index));
                class_base_class_defines.push_back(class_base_class_def);
            }
            class_def.set("class_base_class_defines", class_base_class_defines);
        }

        Mustache::data class_field_defines = Mustache::data::type::list;
        genClassFieldRenderData(class_temp, class_field_defines);
        class_def.set("class_field_defines", class_field_defines);

        
        Mustache::data class_method_defines = Mustache::data::type::list;
        genClassMethodRenderData(class_temp, class_method_defines);
        class_def.set("class_method_defines", class_method_defines);
    }
    void GeneratorInterface::genClassFieldRenderData(std::shared_ptr<Class> class_temp, Mustache::data& feild_defs)
    {
        static const std::string vector_prefix = "std::vector<";

        for (const auto& field : class_temp->m_fields)
        {
            Mustache::data filed_define;

            filed_define.set("class_field_name", field.m_name);
            filed_define.set("class_field_type", field.m_type);
            filed_define.set("class_field_display_name", field.m_display_name);
            bool is_vector = field.m_type.find(vector_prefix) == 0;
            filed_define.set("class_field_is_vector", is_vector);
            genFieldDescriptorRenderData(field, filed_define);
            feild_defs.push_back(filed_define);
        }
    }

    void GeneratorInterface::genFieldDescriptorRenderData(const Field& field, Mustache::data& filed_define)
    {
        // C-string literals live inside the generated header; escape values that
        // already contain quote or backslash characters. The templates render these
        // unescaped (triple braces), so no HTML entity can leak into the code.
        const auto c_string = [](const std::string& value) {
            std::string escaped;
            escaped.reserve(value.size());
            for (const char c : value)
            {
                if (c == '"' || c == '\\')
                    escaped.push_back('\\');
                escaped.push_back(c);
            }
            return escaped;
        };
        filed_define.set("class_field_label", c_string(field.m_label));
        filed_define.set("class_field_category", c_string(field.m_category));
        filed_define.set("class_field_unit", c_string(field.m_unit));
        filed_define.set("class_field_widget", c_string(field.m_widget));
        filed_define.set("class_field_asset_type", c_string(field.m_asset_type));
        filed_define.set("class_field_apply", c_string(field.m_apply));
        std::string options;
        if (!field.m_options.empty())
        {
            if (field.m_options.front() == '|' || field.m_options.back() == '|' || field.m_options.find("||") != std::string::npos)
                throw std::runtime_error(field.m_name + ": empty option label");
            for (const auto& option : Utils::split(field.m_options, "|"))
                options += c_string(option) + "\\000";
        }
        filed_define.set("class_field_options", options);

        const auto number = [&](const std::string& text) {
            if (text.empty()) return 0.f;
            size_t end = 0;
            const float value = std::stof(text, &end);
            if (end != text.size() || !std::isfinite(value))
                throw std::runtime_error(field.m_name + ": invalid numeric annotation " + text);
            return value;
        };
        const float low = number(field.m_min), high = number(field.m_max), step = number(field.m_step);
        if ((!field.m_min.empty() && !field.m_max.empty() && high < low) || step < 0)
            throw std::runtime_error(field.m_name + ": invalid field range or step");
        const auto literal = [](float value) {
            std::ostringstream out;
            out << std::showpoint << std::setprecision(std::numeric_limits<float>::max_digits10) << value << 'f';
            return out.str();
        };
        filed_define.set("class_field_min", literal(low));
        filed_define.set("class_field_max", literal(high));
        filed_define.set("class_field_step", literal(step));
        filed_define.set("class_field_bounded", (!field.m_min.empty() || !field.m_max.empty()) &&
                          (field.m_type == "float" || field.m_type == "int" || field.m_type == "double"));
        filed_define.set("class_field_has_min", !field.m_min.empty());
        filed_define.set("class_field_has_max", !field.m_max.empty());
        filed_define.set("class_field_read_only", field.m_read_only);
        filed_define.set("class_field_exclusive", field.m_exclusive);
    }

    void GeneratorInterface::genClassMethodRenderData(std::shared_ptr<Class> class_temp, Mustache::data& method_defs)
    {
        for (const auto& method : class_temp->m_methods)
        {
            Mustache::data method_define;

            method_define.set("class_method_name", method);
            method_defs.push_back(method_define);
        }
    }
} // namespace Generator
