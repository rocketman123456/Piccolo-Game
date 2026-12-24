#include "class.h"

Class::Class(const AstNode& declaration, const MetaInfo& meta) :
    m_name(declaration["name"].string_value()), m_serialize(meta.hasFields())
{
    for (const auto& base : declaration["bases"].array_items())
        m_base_classes.emplace_back(base["type"]["qualType"].string_value());

    for (const auto& child : declaration["inner"].array_items())
    {
        const auto& kind = child["kind"].string_value();
        if (child["isImplicit"].bool_value() || (kind != "FieldDecl" && kind != "CXXMethodDecl"))
            continue;

        const bool method = kind == "CXXMethodDecl";
        if (!meta.includes(MetaInfo(child), method))
            continue;

        auto name = child["name"].string_value();
        if (method)
        {
            m_methods.emplace_back(name);
            continue;
        }
        auto type = child["type"]["qualType"].string_value();
        if (type.empty() || name.empty())
            throw std::runtime_error("Missing reflected field type or name in " + m_name);
        Utils::replaceAll(type, " ", "");
        Utils::replaceAll(type, "Piccolo::", "");
        m_fields.push_back({name, type, Utils::getNameWithoutFirstM(name)});
    }
}
