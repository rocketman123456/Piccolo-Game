#include "class.h"

namespace
{
    // Strip surrounding quotes from an annotation value, e.g. "Volume" -> Volume.
    std::string unquote(std::string value)
    {
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
            value = value.substr(1, value.size() - 2);
        Utils::replaceAll(value, "\\\"", "\"");
        Utils::replaceAll(value, "\\\\", "\\");
        return value;
    }
} // namespace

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
        const MetaInfo member_meta(child);
        if (!meta.includes(member_meta, method))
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

        Field field;
        field.m_name         = name;
        field.m_type         = type;
        field.m_display_name = Utils::getNameWithoutFirstM(name);
        field.m_label        = unquote(member_meta.descriptor(NativeProperty::Label));
        field.m_category     = unquote(member_meta.descriptor(NativeProperty::Category));
        field.m_unit         = unquote(member_meta.descriptor(NativeProperty::Unit));
        field.m_widget       = unquote(member_meta.descriptor(NativeProperty::Widget));
        field.m_asset_type   = unquote(member_meta.descriptor(NativeProperty::AssetType));
        field.m_apply        = unquote(member_meta.descriptor(NativeProperty::Apply));
        field.m_options      = unquote(member_meta.descriptor(NativeProperty::Options));
        field.m_min          = unquote(member_meta.descriptor(NativeProperty::Min));
        field.m_max          = unquote(member_meta.descriptor(NativeProperty::Max));
        field.m_step         = unquote(member_meta.descriptor(NativeProperty::Step));
        field.m_read_only    = member_meta.has(NativeProperty::ReadOnly);
        field.m_exclusive    = member_meta.has(NativeProperty::Exclusive);
        m_fields.push_back(std::move(field));
    }
}
