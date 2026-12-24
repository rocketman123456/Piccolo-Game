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

private:
    bool has(const std::string& key) const { return m_flags.count(key) != 0; }

    std::unordered_set<std::string> m_flags;
};
