#pragma once

#include "common/schema_module.h"

class MetaParser
{
public:
    void parse(const std::string& ast_file);
    void generateFiles(const std::string& source_directory) const;

private:
    void visit(const AstNode& node, const std::string& scope);

    std::unordered_map<std::string, std::string>  m_type_table;
    std::map<std::string, SchemaMoudle>           m_schema_modules;
};
