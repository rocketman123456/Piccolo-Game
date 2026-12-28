#pragma once
#include "runtime/core/math/transform.h"
#include "runtime/core/meta/reflection/reflection.h"

namespace Piccolo
{
    REFLECTION_TYPE(SubMeshRes)
    CLASS(SubMeshRes, Fields)
    {
        REFLECTION_BODY(SubMeshRes);

    public:
        META(Enable, Label="Mesh File", Category="Geometry", AssetType="Mesh", Apply="Rebuild")
        std::string m_obj_file_ref;
        META(Enable, Label="Transform", Category="Geometry", Apply="Rebind")
        Transform   m_transform;
        META(Enable, Label="Material", Category="Appearance", AssetType="Material", Apply="Rebind")
        std::string m_material;
    };

    REFLECTION_TYPE(MeshComponentRes)
    CLASS(MeshComponentRes, Fields)
    {
        REFLECTION_BODY(MeshComponentRes);

    public:
        META(Enable, Label="Sub Meshes", Category="Geometry", Widget="List", AssetType="Mesh", Apply="Rebuild")
        std::vector<SubMeshRes> m_sub_meshes;
    };
} // namespace Piccolo