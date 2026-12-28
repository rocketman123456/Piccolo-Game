#include "meta_info.h"

namespace
{
    // Clang prints a C string literal inside the JSON value (including octal UTF-8 bytes).
    std::string decodeLiteral(const std::string& input)
    {
        std::string output;
        for (size_t i = 0; i < input.size(); ++i)
        {
            if (input[i] != '\\' || i + 1 == input.size())
            {
                output += input[i];
                continue;
            }
            char c = input[++i];
            if (c >= '0' && c <= '7')
            {
                int byte = c - '0';
                for (int j = 0; j < 2 && i + 1 < input.size() && input[i + 1] >= '0' && input[i + 1] <= '7'; ++j)
                    byte = byte * 8 + input[++i] - '0';
                c = static_cast<char>(byte);
            }
            output += c;
        }
        return output;
    }
}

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
        const auto flags = decodeLiteral(literal.substr(prefix.size(), literal.size() - prefix.size() - 1));
        size_t start = 0;
        bool quoted = false;
        for (size_t i = 0; i <= flags.size(); ++i)
        {
            if (i < flags.size())
            {
                if (quoted && flags[i] == '\\') { ++i; continue; }
                if (flags[i] == '"') quoted = !quoted;
                if (quoted || flags[i] != ',') continue;
            }
            auto flag = flags.substr(start, i - start);
            start = i + 1;
            flag = Utils::trim(flag, " \t\r\n");
            const auto eq = flag.find('=');
            if (eq == std::string::npos)
            {
                m_flags.emplace(flag.substr(0, flag.find(':')), std::string());
                continue;
            }
            // Keep the raw value (with quotes). Keys are stored unquoted.
            auto key = flag.substr(0, eq);
            auto value = flag.substr(eq + 1);
            m_flags.emplace(Utils::trim(key, " \t\r\n"), Utils::trim(value, " \t\r\n"));
        }
    }
}

const std::string& MetaInfo::descriptor(const std::string& key) const
{
    static const std::string k_empty;
    const auto iter = m_flags.find(key);
    return iter == m_flags.end() ? k_empty : iter->second;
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
