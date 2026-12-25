#pragma once

#include "runtime/resource/asset_registry/asset_registry.h"

#include "runtime/core/meta/json.h"
#include <memory>
#include <string>
#include <vector>

namespace Piccolo
{
    struct EditorFileNode;
    using EditorFileNodeArray = std::vector<std::shared_ptr<EditorFileNode>>;

    struct EditorFileNode
    {
        std::string         m_file_name;
        std::string         m_file_type;
        std::string         m_file_path; // Relative to the configured binary root, including the asset folder.
        int                 m_node_depth;
        EditorFileNodeArray m_child_nodes;

        EditorFileNode(const std::string& name, const std::string& type, const std::string& path, int depth) :
            m_file_name(name), m_file_type(type), m_file_path(path), m_node_depth(depth)
        {}
    };

    class EditorFileService
    {
    public:
        void        buildEngineFileTree();
        const AssetRegistry& registry() const;
        const Json& componentPresets() const { return m_presets; }
        std::vector<std::string> takeChangedAssets();
        const std::string* drawDependencies(const std::string& path) const; // Clicked neighbor, if any.
        std::string renderingProfileForLevel(const std::string& level_url) const;

        EditorFileNode*            getEditorRootNode() { return &m_root_node; }
        const EditorFileNodeArray& getFiles() const { return m_files; }

    private:
        EditorFileNode      m_root_node {"asset", "Folder", "asset", -1};
        EditorFileNodeArray m_files;
        Json m_presets;
    };
} // namespace Piccolo
