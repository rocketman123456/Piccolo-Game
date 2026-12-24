#include "meta_info.h"

MetaInfo::MetaInfo(const AstNode& declaration)
{
    for (const auto& attr : declaration["inner"].array_items())
    {
        if (attr["kind"].string_value() != "AnnotateAttr")
            continue;

        // The string literal may be wrapped in a ConstantExpr and implicit casts.
        const AstNode* arg = &attr["inner"][0];
        while (!arg->is_null() && (*arg)["kind"].string_value() != "StringLiteral")
            arg = &(*arg)["inner"][0];
        const auto& literal = (*arg)["value"].string_value();
        static const std::string prefix = "\"piccolo:";
        if (literal.compare(0, prefix.size(), prefix) != 0)
            continue;

        source_file = attr["range"]["begin"]["expansionLoc"]["file"].string_value();
        const auto flags = literal.substr(prefix.size(), literal.size() - prefix.size() - 1);
        for (auto flag : Utils::split(flags, ","))
        {
            flag = flag.substr(0, flag.find(':'));
            m_flags.insert(Utils::trim(flag, " \t\r\n"));
        }
    }
}

bool MetaInfo::hasFields() const
{
    return has(NativeProperty::All) || has(NativeProperty::Fields) || has(NativeProperty::WhiteListFields);
}

bool MetaInfo::hasMethods() const
{
    return has(NativeProperty::All) || has(NativeProperty::Methods) || has(NativeProperty::WhiteListMethods);
}

bool MetaInfo::includes(const MetaInfo& member, bool method) const
{
    return ((has(NativeProperty::All) || has(method ? NativeProperty::Methods : NativeProperty::Fields)) &&
            !member.has(NativeProperty::Disable)) ||
           (has(method ? NativeProperty::WhiteListMethods : NativeProperty::WhiteListFields) &&
            member.has(NativeProperty::Enable));
}
