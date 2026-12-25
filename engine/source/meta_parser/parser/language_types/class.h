#pragma once

#include "meta/meta_info.h"

struct Field
{
    std::string m_name;
    std::string m_type;
    std::string m_display_name;

    // Annotation-derived descriptor values; keys mirror NativeProperty names.
    std::string m_label;
    std::string m_category;
    std::string m_unit;
    std::string m_widget;
    std::string m_asset_type;
    std::string m_apply;
    std::string m_options;
    std::string m_min;
    std::string m_max;
    std::string m_step;
    bool        m_read_only {false};
    bool        m_exclusive {false};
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
