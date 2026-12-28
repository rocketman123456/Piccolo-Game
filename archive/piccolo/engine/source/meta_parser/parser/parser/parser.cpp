#include "parser.h"

#include "generator/reflection_generator.h"
#include "generator/serializer_generator.h"
#include "language_types/class.h"

void MetaParser::parse(const std::string& ast_file)
{
    std::ifstream input(ast_file, std::ios::binary);
    if (!input)
        throw std::runtime_error("Cannot open " + ast_file);

    // -ast-dump-filter emits one JSON document per matching declaration.
    std::string contents(fs::file_size(ast_file), '\0');
    if (!input.read(contents.data(), contents.size()))
        throw std::runtime_error("Cannot read " + ast_file);
    std::string error;
    const auto roots = AstNode::parse_multi(contents, error);
    if (!error.empty())
        throw std::runtime_error("Invalid Clang AST in " + ast_file + ": " + error);

    for (const auto& root : roots)
        visit(root, "");
    if (m_schema_modules.empty())
        throw std::runtime_error("No reflected classes found. Check that clang++ emits annotate arguments in its JSON AST.");
}

void MetaParser::visit(const AstNode& node, const std::string& scope)
{
    const auto& kind = node["kind"].string_value();
    const auto& name = node["name"].string_value();
    if (kind == "NamespaceDecl" && !name.empty())
    {
        const std::string nested = scope + name + "::";
        for (const auto& child : node["inner"].array_items())
            visit(child, nested);
    }
    else if (kind == "CXXRecordDecl" && node["completeDefinition"].bool_value())
    {
        const MetaInfo meta(node);
        if (!meta.hasFields() && !meta.hasMethods())
            return;

        if (name.empty() || meta.source_file.empty())
            throw std::runtime_error("Missing name or source file for reflected class " + name);

        m_schema_modules[meta.source_file].classes.emplace_back(std::make_shared<Class>(node, meta));
        m_type_table[scope + name] = meta.source_file;
    }
}

void MetaParser::generateFiles(const std::string& source_directory) const
{
    std::cout << "Generating " << m_type_table.size() << " reflected types from " << m_schema_modules.size()
              << " headers\n";
    auto get_include = [this](const std::string& name) {
        auto iter = m_type_table.find(name);
        return iter == m_type_table.end() ? std::string() : iter->second;
    };
    Generator::SerializerGenerator serializer(source_directory, get_include);
    Generator::ReflectionGenerator reflection(source_directory, get_include);
    for (const auto& schema : m_schema_modules)
    {
        serializer.generate(schema.first, schema.second);
        reflection.generate(schema.first, schema.second);
    }
    serializer.finish();
    reflection.finish();
}
