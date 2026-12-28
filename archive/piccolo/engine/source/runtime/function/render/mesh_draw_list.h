#pragma once

#include "runtime/function/render/render_common.h"

#include <algorithm>
#include <functional>
#include <vector>

namespace Piccolo
{
    // Borrows nodes from one contiguous visibility list until the pass finishes recording.
    class MeshDrawList
    {
    public:
        enum class Key
        {
            Mesh,
            MaterialAndMesh
        };

        struct Batch
        {
            const RenderMeshNode* const* nodes;
            uint32_t                     count;
        };

        // Bind resources once per group, even if its instances span several draw calls.
        struct Group
        {
            const RenderMeshNode* const* nodes;
            size_t                       remaining;

            Batch takeBatch()
            {
                const auto count = static_cast<uint32_t>(std::min<size_t>(remaining, s_mesh_per_drawcall_max_instance_count));
                const Batch batch {nodes, count};
                nodes += count;
                remaining -= count;
                return batch;
            }
        };

        void   clear() { m_nodes.clear(); }
        void   add(const RenderMeshNode& node) { m_nodes.push_back(&node); }
        bool   empty() const { return m_nodes.empty(); }
        size_t size() const { return m_nodes.size(); }

        void sort(Key key)
        {
            m_key = key;
            std::sort(m_nodes.begin(), m_nodes.end(), [key](const auto* a, const auto* b) {
                if (key == Key::MaterialAndMesh && a->ref_material != b->ref_material)
                    return std::less<>{}(a->ref_material, b->ref_material);
                if (a->ref_mesh != b->ref_mesh)
                    return std::less<>{}(a->ref_mesh, b->ref_mesh);
                // Preserve scene order within each group without a stable-sort buffer.
                return a < b;
            });
        }

        Group nextGroup(size_t& cursor) const
        {
            const auto  first = cursor++;
            const auto* node  = m_nodes[first];
            while (cursor < size() && m_nodes[cursor]->ref_mesh == node->ref_mesh &&
                   (m_key == Key::Mesh || m_nodes[cursor]->ref_material == node->ref_material))
                ++cursor;
            return {m_nodes.data() + first, cursor - first};
        }

    private:
        Key                                m_key {Key::Mesh};
        std::vector<const RenderMeshNode*> m_nodes;
    };
} // namespace Piccolo
