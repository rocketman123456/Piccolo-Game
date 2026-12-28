#pragma once

#include "common/precompiled.h"

class MetaInfo
{
public:
    explicit MetaInfo(const AstNode& declaration);

    bool hasFields() const;
    bool hasMethods() const;
    bool includes(const MetaInfo& member, bool method) const;

    std::string source_file;

    // Descriptor lookup for reflected fields. Values keep their annotation quotes;
    // bare flags return an empty string.
    const std::string& descriptor(const std::string& key) const;

    // True when the annotation carries the flag, with or without a value.
    bool has(const std::string& key) const { return m_flags.count(key) != 0; }

private:
    std::unordered_map<std::string, std::string> m_flags;
};
