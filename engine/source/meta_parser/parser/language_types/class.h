#pragma once

#include "meta/meta_info.h"

struct Field
{
    std::string m_name;
    std::string m_type;
    std::string m_display_name;
};

class Class
{
public:
    Class(const AstNode& declaration, const MetaInfo& meta);

    const std::string& getClassName() const { return m_name; }
    bool shouldCompileFields() const { return m_serialize; }

    std::vector<std::string> m_base_classes;
    std::vector<Field>       m_fields;
    std::vector<std::string> m_methods;

private:
    std::string m_name;
    bool        m_serialize;
};
