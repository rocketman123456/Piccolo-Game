#include "runtime/core/math/transform.h"
#include "runtime/function/render/light_clusters.h"
#include "runtime/function/render/mesh_draw_list.h"
#include "runtime/function/render/point_shadow_atlas.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/render_helper.h"
#include "runtime/function/render/render_resource.h"
#include "runtime/function/render/render_scene.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <vector>

using namespace Piccolo;

static void checkInstanceIds()
{
    GuidAllocator<GameObjectPartId> ids;
    for (size_t i = 1; i <= 128; ++i)
        if (ids.allocGuid({i, 0}) != i || ids.allocGuid({i, 0}) != i)
            throw std::runtime_error("Duplicate or non-contiguous initial picking ID");
    ids.freeElement({67, 0});
    ids.freeGuid(4);
    ids.freeElement({4, 0});
    ids.freeGuid(4);
    GameObjectPartId part;
    size_t           id = 0;
    if (ids.getGuidRelatedElement(67, part) || ids.getElementGuid({4, 0}, id) || ids.allocGuid({5, 1}) != 4 ||
        ids.allocGuid({6, 1}) != 67 || ids.allocGuid({7, 1}) != 129 || !ids.getGuidRelatedElement(4, part) ||
        !(part == GameObjectPartId {5, 1}))
        throw std::runtime_error("Freed IDs were not reused once each in ascending order");
    ids.freeGuid(67);
    ids.clear();
    if (ids.hasElement({7, 1}) || ids.getGuidRelatedElement(4, part) || ids.allocGuid({0, 0}) != 1)
        throw std::runtime_error("Allocator retained stale IDs after clear");
}

static void checkCulling()
{
    const BoundingBox box {{-2, -1, -3}, {1, 4, 2}};
    auto              matrix = Matrix4x4::IDENTITY;
    matrix[0][0]             = -2.f;
    matrix[0][1]             = .5f;
    matrix[1][2]             = -.25f;
    matrix[0][3] = matrix[1][3] = matrix[2][3] = -16.f;
    for (float perspective : {0.f, .125f})
    {
        matrix[3][2]      = perspective;
        const auto bounds = BoundingBoxTransform(box, matrix);
        Vector3    lo(100, 100, 100), hi(-100, -100, -100);
        for (float x : {-2.f, 1.f})
            for (float y : {-1.f, 4.f})
                for (float z : {-3.f, 2.f})
                {
                    const auto    p = matrix * Vector4(x, y, z, 1.f);
                    const Vector3 corner {p.x / p.w, p.y / p.w, p.z / p.w};
                    lo.makeFloor(corner);
                    hi.makeCeil(corner);
                }
        if (bounds.min_bound.distance(lo) > 1e-5f || bounds.max_bound.distance(hi) > 1e-5f)
            throw std::runtime_error("Transformed bounds disagree with the eight projected corners");
    }
    const auto view = CreateClusterFrustumFromMatrix(Matrix4x4::IDENTITY, -1, 1, -1, 1, 0, 1);
    if (!TiledFrustumIntersectBox(view, {{1, 0, 0}, {2, 1, 1}}) ||
        TiledFrustumIntersectBox(view, {{0, 0, 1.1f}, {1, 1, 2}}) ||
        TiledFrustumIntersectBox(view, {{-1, -1, -1}, {0, 0, -.1f}}) ||
        BoxIntersectsWithSphere(box, {{2, 5, 2}, 1.f}) || !BoxIntersectsWithSphere(box, {{2, 4, 2}, 1.f}))
        throw std::runtime_error("Incorrect frustum or sphere boundary culling");
}

static void checkDrawOrder()
{
    VulkanMesh meshes[2] {};
    VulkanPBRMaterial materials[2] {};
    RenderMeshNode nodes[5] {};
    MeshDrawList draws;
    for (size_t i = 0; i < 5; ++i)
    {
        nodes[i].ref_mesh = &meshes[i == 1];
        nodes[i].ref_material = &materials[i == 0 || i == 3];
        draws.add(nodes[i]);
    }
    size_t cursor = 0;
    const auto expectGroup = [&](std::initializer_list<size_t> indices) {
        if (cursor >= draws.size())
            throw std::runtime_error("Missing mesh group");
        auto group = draws.nextGroup(cursor);
        if (group.remaining != indices.size())
            throw std::runtime_error("Unexpected material or mesh boundary");
        const auto batch = group.takeBatch();
        size_t     i     = 0;
        for (const auto index : indices)
            if (batch.nodes[i++] != &nodes[index])
                throw std::runtime_error("Instance order changed within a mesh group");
    };

    draws.sort(MeshDrawList::Key::MaterialAndMesh);
    expectGroup({2, 4});
    expectGroup({1});
    expectGroup({0, 3});
    if (cursor != draws.size())
        throw std::runtime_error("Unexpected geometry instances");

    draws.clear();
    for (const auto& node : nodes)
        if (&node != &nodes[2])
            draws.add(node);
    draws.sort(MeshDrawList::Key::Mesh);
    cursor = 0;
    expectGroup({0, 3, 4});
    expectGroup({1});
    if (cursor != draws.size())
        throw std::runtime_error("Filtered draw retained stale instances");
}

static void checkMeshBatch()
{
    RenderSwapData queue;
    auto parts = std::make_shared<MeshParts>(2);
    queue.addDeleteGameObject(GameObjectDesc {1});
    queue.addDeleteGameObject(GameObjectDesc {2});
    queue.cancelGameObjectDeletion(1);
    (*parts)[1].m_transform_desc.m_transform_matrix[0][3] = 3.f;
    auto model = Matrix4x4::IDENTITY;
    model[0][0] = 2.f;
    auto bones = std::make_shared<JointPalette>(64);
    const auto* original = bones->data();
    queue.addDirtyGameObject(GameObjectDesc {1, std::move(parts), model, std::move(bones)});
    model[0][0] = 4.f;
    if (!queue.m_game_object_to_delete || queue.m_game_object_to_delete->m_game_object_descs.size() != 1 ||
        queue.m_game_object_to_delete->getNextProcessObject().getId() != 2)
        throw std::runtime_error("Restored mesh was deleted or restored an unrelated object in the same frame");
    const auto& queued = queue.m_game_object_resource_desc->getNextProcessObject();
    if (queued.joints()->data() != original || queued.partTransform(1).getTrans().x != 6.f ||
        queued.partTransform(0).getTrans().x != 0.f)
        throw std::runtime_error("Queued mesh lost its pose or applied local transforms in the wrong order");

    constexpr size_t     range  = sizeof(MeshPerdrawcallVertexBlendingStorageBufferObject);
    constexpr size_t     stride = s_mesh_vertex_blending_max_joint_count * sizeof(Matrix4x4);
    std::vector<uint8_t> data(range + 4096);
    StorageBuffer        storage {};
    storage._global_upload_ringbuffer_memory_pointer = data.data();
    storage._global_upload_ringbuffers_begin         = {17};
    storage._global_upload_ringbuffers_end           = {17};
    storage._global_upload_ringbuffers_size          = {static_cast<uint32_t>(data.size() - 17)};
    VulkanMesh mesh {};
    mesh.enable_vertex_blending = true;
    Matrix4x4 bone              = Matrix4x4::IDENTITY;
    bone[0][3]                  = 42.f;
    RenderMeshNode rigid {};
    rigid.ref_mesh              = &mesh;
    rigid.model_matrix          = &Matrix4x4::IDENTITY;
    rigid.occlusion_radius      = 3.f;
    auto skin                   = rigid;
    skin.joint_matrices         = &bone;
    skin.joint_count            = 1;
    skin.enable_vertex_blending = true;
    const RenderMeshNode* nodes[] {&rigid, &skin};
    const auto            batch = storage.uploadMeshBatch(0, nodes, 2);
    VulkanMeshInstance    instances[2];
    Matrix4x4             uploaded;
    std::memcpy(instances, data.data() + batch.instances, sizeof(instances));
    std::memcpy(&uploaded, data.data() + batch.joints + stride, sizeof(uploaded));
    auto& end = storage._global_upload_ringbuffers_end.front();
    if (batch.instances != 256 || batch.joints != 512 || end != batch.joints + 2 * stride ||
        instances[0].enable_vertex_blending >= 0 || instances[0].occlusion_radius != 3.f ||
        instances[1].enable_vertex_blending <= 0 || uploaded != bone)
        throw std::runtime_error("Mixed mesh batch lost skinning, alignment or instance data");
    const auto single = storage.uploadMeshBatch(0, nodes, 1);
    if (single.joints || end != single.instances + sizeof(VulkanMeshInstance))
        throw std::runtime_error("Rigid draw reserved joint storage");
    const auto saved    = end;
    bool       rejected = false;
    try
    {
        storage.reserveFrameBytes(0, 1, range);
    }
    catch (const std::runtime_error&)
    {
        rejected = true;
    }
    if (!rejected || end != saved)
        throw std::runtime_error("Out-of-frame descriptor was accepted or moved the cursor");
}

static void checkVisibility()
{
    RenderScene scene;
    auto        camera                                                = std::make_shared<RenderCamera>();
    AssetManager assets;
    auto resources = std::make_shared<RenderResource>(assets);
    resources->m_mesh_perframe_storage_buffer_object.proj_view_matrix = Matrix4x4::IDENTITY;
    resources->m_vulkan_meshes.try_emplace(1);
    resources->m_vulkan_pbr_materials.try_emplace(1);
    resources->m_point_lights.push_back({{3, 0, 0}, 1.f, {}, PointShadowTile {0, 0, 512}.pack()});
    resources->m_point_light_stats.allocated = 1;
    scene.m_occlusion                        = {{1}, 4.f, .5f};
    for (size_t i : {1, 2})
    {
        auto& entity                = scene.getOrCreateEntity({i, 0});
        entity.m_mesh_asset_id      = 1;
        entity.m_material_asset_id  = 1;
        entity.setGeometry(Matrix4x4::getTrans({i == 1 ? 0.f : 3.f, 0, 0}), {Vector3::ZERO, {.25f, .25f, .25f}});
    }
    scene.updateVisibleObjects(resources, camera);
    const auto& main  = scene.m_main_camera_visible_mesh_nodes;
    const auto& sun   = scene.m_directional_light_visible_mesh_nodes;
    const auto& lamps = scene.m_point_lights_visible_mesh_nodes;
    if (main.size() != 1 || main[0].occlusion_radius != .5f || sun.size() != 2 || sun[0].occlusion_radius != 0.f ||
        lamps.size() != 1 || lamps[0].node_id != sun[1].node_id)
        throw std::runtime_error("Main camera occlusion or culling changed the shadow casters");
    scene.m_render_entities[0].m_self_lit = true;
    scene.m_render_entities[1].m_self_lit = true;
    scene.m_environment.lighting.z = 1.f;
    scene.updateVisibleObjects(resources, camera);
    if (main.size() != 1 || !sun.empty() || !lamps.empty())
        throw std::runtime_error("Emissive overlays blocked light");
    scene.m_environment.lighting.y = 0.f;
    scene.updateVisibleObjects(resources, camera);
    if (!main.empty() || !sun.empty() || !lamps.empty())
        throw std::runtime_error("Fully faded overlays survived in a draw list");
    scene.m_environment.lighting.z = 0.f;
    scene.m_directional_light.m_cast_shadows = false;
    resources->m_point_light_stats.allocated = 0;
    scene.m_occlusion                        = {};
    scene.updateVisibleObjects(resources, camera);
    if (main.size() != 1 || main[0].occlusion_radius != 0.f || !sun.empty() || !lamps.empty())
        throw std::runtime_error("Stale shadow casters or occlusion after disabling shadows");

    // Out-of-view meshes still cast into allocated lights, including tangencies.
    for (size_t i = 3; i < 132; ++i)
    {
        auto& entity = scene.getOrCreateEntity({i, 0});
        entity.m_mesh_asset_id = entity.m_material_asset_id = 1;
        entity.setGeometry(Matrix4x4::getTrans(float(i), 0, 0), {Vector3::ZERO, Vector3::ZERO});
    }
    for (size_t i = 1; i < 24; ++i)
        resources->m_point_lights.push_back({{float(i * 5), 0, 0}, 1.f, {}, i % 4 ? 1u : 0u});
    resources->m_point_light_stats.allocated = 19;
    for (int frame = 0; frame < 2; ++frame)
    {
        scene.updateVisibleObjects(resources, camera);
        size_t found = 0;
        for (const auto& entity : scene.m_render_entities)
        {
            const auto& lights = resources->m_point_lights;
            const bool hits = std::any_of(lights.begin(), lights.end(), [&](const auto& light) {
                return light.shadow_tile && BoxIntersectsWithSphere(*entity.worldBounds(), {light.position, light.radius});
            });
            if (hits && (found >= lamps.size() || lamps[found++].node_id != entity.m_instance_id))
                throw std::runtime_error("Shadow index missed or reordered a caster");
        }
        if (found != lamps.size())
            throw std::runtime_error("Shadow index retained stale casters");
        for (auto& light : resources->m_point_lights)
            light.position.y += 8.f;
    }
}

static void checkLightClusters()
{
    using Grid = LightClusters;
    static_assert(Grid::columns == 16 && Grid::rows == 9 && Grid::slices == 16);
    constexpr uint32_t cells     = Grid::columns * Grid::rows * Grid::slices;
    constexpr float    near_clip = .125f, far_clip = 512.f;
    RenderCamera       camera;
    camera.setAspect(16.f / 9.f);
    camera.m_znear = near_clip;
    camera.m_zfar  = far_clip;
    camera.lookAt({-4, -7, 2}, {-1, -3, 3}, Vector3::UNIT_Z);
    const auto projection = camera.getPersProjMatrix();
    const auto proj_view  = projection * camera.getViewMatrix();
    const auto world      = [&](float x, float y, float depth) {
        return camera.position() + depth * (camera.forward() + camera.right() * (x / projection[0][0]) +
                                            camera.up() * (y / projection[1][1]));
    };
    std::vector<VulkanScenePointLight> lights;
    auto                               add = [&](Vector3 position, float radius) {
        auto& light     = lights.emplace_back();
        light.position  = position;
        light.radius    = radius;
        light.intensity = Vector3::UNIT_SCALE;
    };
    for (int i = 0; i < 32; ++i)
        add(world(0, 0, 8), .3f);
    add(world(0, 0, -.05f), .3f); // Light center behind the eye, reaching past the near plane.
    add(world(1.05f, -.85f, 4), .8f);
    add(world(-.85f, .8f, 100), 17.f);
    add(world(.4f, -.3f, 515), 30.f);

    Grid grid;
    grid.build(lights, proj_view, far_clip, near_clip, 65536);
    const auto& ids = grid.indices;
    if (ids.size() < cells + 1 || ids.front() != cells + 1 || ids[cells] != ids.size() || ids.size() >= 2 * cells ||
        !(std::abs(grid.depth_scale - 16.f / 12.f) < 1e-5f) || !(std::abs(grid.depth_bias - 4.f) < 1e-5f))
        throw std::runtime_error("Invalid light cluster offsets or ineffective sparse culling");
    for (uint32_t cell = 0; cell < cells; ++cell)
    {
        if (ids[cell] > ids[cell + 1] || ids[cell + 1] > ids.size())
            throw std::runtime_error("Invalid light cluster range");
        for (uint32_t i = ids[cell]; i < ids[cell + 1]; ++i)
            if (ids[i] >= lights.size() || (i > ids[cell] && ids[i - 1] >= ids[i]))
                throw std::runtime_error("Cluster light IDs must be unique and in source order");
    }

    // Reproduce the shader lookup from clip coordinates, then compare with a brute-force sphere test.
    auto sample = [&](const Vector3& point) {
        const auto clip = proj_view * Vector4(point, 1.f);
        auto       bin  = [](float value, uint32_t count) {
            return static_cast<uint32_t>(std::clamp(std::floor(value), 0.f, float(count - 1)));
        };
        const auto w    = std::max(clip.w, 1e-6f);
        const auto x    = bin((clip.x / w * .5f + .5f) * Grid::columns, Grid::columns);
        const auto y    = bin((clip.y / w * .5f + .5f) * Grid::rows, Grid::rows);
        const auto z    = bin(std::log2(w) * grid.depth_scale + grid.depth_bias, Grid::slices);
        const auto cell = (z * Grid::rows + y) * Grid::columns + x;
        for (uint32_t i = 0; i < lights.size(); ++i)
            if (point.distance(lights[i].position) < lights[i].radius &&
                !std::binary_search(ids.begin() + ids[cell], ids.begin() + ids[cell + 1], i))
                throw std::runtime_error("Cluster omitted an influencing point light");
    };
    for (float depth : {near_clip, .2f, 3.6f, 4.f, 4.4f, 7.8f, 8.f, 8.2f, 90.f, 100.f, 110.f, far_clip})
        for (int y = -9; y <= 9; ++y)
            for (int x = -16; x <= 16; ++x)
                sample(world(x / 16.f, y / 9.f, depth));

    const auto expected = ids;
    grid.build(lights, proj_view, near_clip, far_clip, expected.size());
    if (grid.indices != expected)
        throw std::runtime_error("Reversed clip distances or an exact budget changed the cluster list");
    grid.build(lights, proj_view, near_clip, far_clip, expected.size() - 1);
    if (!grid.indices.empty())
        throw std::runtime_error("Overflow must select the full light list, never a truncated grid");
    grid.build(lights, proj_view, near_clip, far_clip, cells);
    if (!grid.indices.empty())
        throw std::runtime_error("Cluster header exceeded the buffer budget");
    grid.build(lights, proj_view, near_clip, far_clip, expected.size());
    grid.build({}, proj_view, near_clip, far_clip, expected.size());
    if (!grid.indices.empty())
        throw std::runtime_error("Empty scene retained stale clusters");
    grid.build(lights, proj_view, near_clip, near_clip, expected.size());
    if (!grid.indices.empty())
        throw std::runtime_error("Degenerate clip planes must disable logarithmic depth slicing");
    lights.resize(4096, lights.front());
    for (auto& light : lights)
        light.radius = 1024.f;
    grid.build(lights, proj_view, near_clip, far_clip, 65536);
    if (!grid.indices.empty())
        throw std::runtime_error("Dense overlapping lights exceeded the cluster budget");
}

static void checkPointAtlas()
{
    using Tile = PointShadowTile;
    RenderCamera camera;
    camera.setAspect(1.f);
    camera.lookAt(Vector3::ZERO, Vector3::UNIT_Y, Vector3::UNIT_Z);
    const auto                         matrix = camera.getPersProjMatrix() * camera.getViewMatrix();
    std::vector<VulkanScenePointLight> lights;
    std::vector<PointLight>            sources;
    const auto prepare = [&] { preparePointLights(sources, matrix, camera.position(), lights); };
    for (const uint32_t count : {1u, 4u, 5u, 15u, 16u, 20u, 64u, 65u, 255u, Tile::capacity, Tile::capacity + 1})
    {
        sources.assign(count, PointLight {{0, 10, 0}, {4.f * Math_PI, 0, 0}, true});
        sources.back().m_position.y = 2.f;
        prepare();
        if (lights.size() != count || !lights.back().shadow_tile || lights.back().position.y != 2.f)
            throw std::runtime_error("Atlas allocation dropped or reordered a light");
        std::vector<bool> cells(Tile::capacity, false);
        size_t            assigned = 0;
        for (const auto& light : lights)
        {
            if (!light.shadow_tile)
                continue;
            ++assigned;
            const auto tile  = Tile::unpack(light.shadow_tile);
            const auto width = tile.side * s_point_shadow_faces;
            if (tile.side < Tile::min_side || tile.side > Tile::max_side || tile.x + width > Tile::width ||
                tile.y + tile.side > Tile::height || tile.x % width || tile.y % tile.side ||
                tile.pack() != light.shadow_tile || tile.side > Tile::unpack(lights.back().shadow_tile).side)
                throw std::runtime_error("Invalid point shadow tile placement or priority");
            for (auto y = tile.y; y < tile.y + tile.side; y += Tile::min_side)
                for (auto x = tile.x; x < tile.x + width; x += s_point_shadow_faces * Tile::min_side)
                {
                    const auto cell = (y / Tile::min_side * Tile::width + x) / (s_point_shadow_faces * Tile::min_side);
                    if (cells.at(cell))
                        throw std::runtime_error("Overlapping point shadow tiles");
                    cells[cell] = true;
                }
        }
        if (assigned != std::min(count, Tile::capacity))
            throw std::runtime_error("Shadow capacity unexpectedly truncated or exceeded");
    }
    // Zero power, invalid position and far outside the frustum should be culled.
    // A light centred just beyond the side plane must remain if its radius reaches inside.
    sources = {{{0, 2, 0}, {}, true},
               {{Math_POS_INFINITY, 10, 0}, {100, 0, 0}, true},
               {{0, -50, 0}, {100, 0, 0}, true},
               {{10.5f, 10, 0}, {100, 0, 0}, false}};
    prepare();
    if (lights.size() != 1 || lights.front().shadow_tile || lights.front().position.x != 10.5f)
        throw std::runtime_error("Point light frustum or shadow flag was ignored");
    sources.front() = {{0, 2, 0}, {1, 1, 1}, true};
    const auto stats = preparePointLights(sources, matrix, camera.position(), lights, false);
    if (stats.visible != 2 || stats.requested != 1 || stats.allocated || lights[0].shadow_tile)
        throw std::runtime_error("Global shadow toggle should retain point lighting");
    sources.clear();
    prepare();
    if (!lights.empty())
        throw std::runtime_error("Removed lights survived a frame");
}

static void checkPointShadowCache()
{
    PointShadowCache                   cache;
    std::vector<VulkanScenePointLight> lights {{{0, 0, 0}, 2.f, {}, PointShadowTile {0, 0, 512}.pack()},
                                               {{10, 0, 0}, 2.f, {}, PointShadowTile {0, 512, 512}.pack()}};
    VulkanMesh                         mesh {};
    Matrix4x4                          model = Matrix4x4::IDENTITY, bone = Matrix4x4::IDENTITY;
    std::vector<RenderMeshNode>        nodes(1);
    auto&                              caster = nodes.front();
    caster.ref_mesh                           = &mesh;
    caster.model_matrix                       = &model;
    caster.node_id                            = 42;
    caster.world_min                          = {-1, -1, -1};
    caster.world_max                          = {1, 1, 1};
    Vector4 wind {};
    const auto check = [&](size_t count, bool preserve, int index = -1) {
        const auto update = cache.update(lights, nodes, wind);
        if (update.redraw.size() != count || update.preserve != preserve ||
            (index >= 0 && update.redraw.at(0).shadow_tile != lights.at(index).shadow_tile))
            throw std::runtime_error("Unexpected shadow cache invalidation");
    };
    check(2, false);
    lights[1].intensity.x = 3.f;
    check(0, true);
    wind = {1,0,.75f,1};
    check(0, true); // No deforming casters yet.
    mesh.has_wind = true;
    wind.w = 2;
    check(1, true, 0);
    check(0, true); // Paused animation.
    wind.w = 3;
    check(1, true, 0);
    wind.z = 0;
    check(1, true, 0); // Return to the authored pose.
    wind.w = 4;
    check(0, true);
    caster.joint_matrices         = &bone;
    caster.enable_vertex_blending = true;
    caster.joint_count            = 1;
    check(1, true, 0);
    bone[0][3] = .3f;
    check(1, true, 0);
    check(0, true);
    model[0][3] = 10.f;
    caster.world_min.x += 10.f;
    caster.world_max.x += 10.f;
    check(2, false);
    nodes.clear();
    check(1, true, 1);
    lights[0].position.z = .5f;
    check(1, true, 0);
    lights[0].radius = 1.f;
    check(1, true, 0);
    lights[1].shadow_tile = 0;
    check(0, true);
    lights[1].shadow_tile = PointShadowTile {0, 512, 512}.pack();
    check(1, true, 1);
    lights.clear();
    check(0, false);
}

static void checkPointShadows()
{
    PointLight light;
    light.m_position = {-3.25f, -8.f, -1.5f};
    light.m_flux     = Vector3::ZERO;
    if (light.calculateRadius() != 0.f)
        throw std::runtime_error("Black point light should have no influence");
    light.m_flux = {Math_PI, 16.f * Math_PI, 4.f * Math_PI};
    if (!(std::abs(light.calculateRadius() - 2.f) < 1e-5f))
        throw std::runtime_error("Point light radius must use the brightest channel");

    // Inverse samplerCube lookup for +X, -X, +Y, -Y, +Z, -Z. Keep this independent
    // of the view-matrix implementation so flipped axes and face swaps are visible.
    auto checkTexel = [&](float u, float v, float radius, float distance, float depth) {
        const float   s = 2.f * u - 1.f;
        const float   t = 2.f * v - 1.f;
        const Vector3 rays[] {{1, -t, -s}, {-1, -t, s}, {s, 1, t}, {s, -1, -t}, {s, -t, 1}, {-s, -t, -1}};
        for (uint32_t face = 0; face < 6; ++face)
        {
            const auto matrix = PointShadowMatrix(light.m_position, radius, face);
            const auto clip   = matrix * Vector4(light.m_position + rays[face] * distance, 1.f);
            if (!(clip.w > 0.f && std::abs(clip.x / clip.w * .5f + .5f - u) < 1e-5f &&
                  std::abs(clip.y / clip.w * .5f + .5f - v) < 1e-5f && std::abs(clip.z / clip.w - depth) < 1e-4f))
                throw std::runtime_error("Point shadow face disagrees with cube UVs or Vulkan depth");
        }
    };
    for (float radius : {light.calculateRadius(), 8.f})
    {
        checkTexel(.5f, .5f, radius, radius * .01f, 0.f);
        checkTexel(.5f, .5f, radius, radius, 1.f);
        checkTexel(17.5f / 256.f, 192.5f / 256.f, radius, radius * .1f, 10.f / 11.f);
        checkTexel(0.f, .75f, radius, radius * .5f, 98.f / 99.f);
        checkTexel(1.f, 0.f, radius, radius * .5f, 98.f / 99.f);
    }

    for (float radius : {0.f, -1.f, Math_POS_INFINITY, std::numeric_limits<float>::quiet_NaN()})
        if (PointShadowMatrix(light.m_position, radius, 0) != Matrix4x4::IDENTITY)
            throw std::runtime_error("Invalid point light radius produced a shadow projection");
    if (PointShadowMatrix(light.m_position, 8.f, 6) != Matrix4x4::IDENTITY)
        throw std::runtime_error("Accepted an invalid point shadow face");
}

static void checkDirectionalShadows()
{
    RenderScene  scene;
    RenderCamera camera;
    auto         projection = [&](Vector3 direction) {
        scene.m_directional_light.m_direction = direction;
        const auto matrix                     = CalculateDirectionalLightCamera(scene, camera);
        for (const auto& row : matrix.m_mat)
            for (float value : row)
                if (!std::isfinite(value))
                    throw std::runtime_error("Non-finite directional shadow matrix");
        return matrix;
    };
    auto inside = [](const Matrix4x4& matrix, Vector3 point) {
        const auto p = matrix.transformAffine(point);
        if (!(std::abs(p.x) < 1.f && std::abs(p.y) < 1.f && p.z > 0.f && p.z < 1.f))
            throw std::runtime_error("Shadow projection clipped a caster or receiver");
        return p;
    };

    inside(projection(Vector3::ZERO), Vector3::ZERO);
    scene.m_render_entities.emplace_back(); // Unloaded mesh has an inverted bounding box.
    auto& caster          = scene.m_render_entities.emplace_back();
    const Vector3 top {-12.f, -16.f, 6.f};
    caster.setGeometry(Matrix4x4::getTrans(top), {Vector3::ZERO, Vector3::ZERO});
    inside(projection(Vector3::UNIT_Z), top);

    auto& floor            = scene.m_render_entities.emplace_back();
    floor.setGeometry(Matrix4x4::IDENTITY, {{-12.f, -16.f, 0.f}, {8.f, 8.f, 0.f}});
    const auto    vertical = projection(Vector3::UNIT_Z);
    const Vector3 base {-12.f, -16.f, 0.f};
    if (vertical != projection(Vector3::ZERO) || inside(vertical, top).z >= inside(vertical, base).z ||
        inside(vertical, base + Vector3::UNIT_Y).y <= inside(vertical, base).y)
        throw std::runtime_error("Expected unflipped shadow coordinates and smaller depth toward the light");
    inside(projection(-Vector3::UNIT_Z), top);

    // The light ray from the off-screen caster lands on the floor in front of the camera.
    camera.setAspect(16.f / 9.f);
    camera.lookAt({-12.f, -18.f, 2.f}, {-12.f, -10.f, 0.f}, Vector3::UNIT_Z);
    const Vector3 light {0.f, -1.f, 1.f};
    const auto    shadow = projection(light);
    const auto    a      = inside(shadow, top);
    const auto    b      = inside(shadow, {-12.f, -10.f, 0.f});
    if (std::abs(a.x - b.x) > 1e-5f || std::abs(a.y - b.y) > 1e-5f || a.z >= b.z)
        throw std::runtime_error("Directional caster and receiver must share a shadow texel in depth order");
    camera.move({0.001f, 0.002f, 0.001f});
    camera.rotate({0.01f, -0.01f});
    if (shadow != projection(light))
        throw std::runtime_error("Camera motion shifted the shadow map for a static scene");
}

int main()
{
    checkInstanceIds();
    checkCulling();
    checkDrawOrder();
    checkMeshBatch();
    checkVisibility();
    checkLightClusters();
    checkPointAtlas();
    checkPointShadowCache();
    checkPointShadows();
    checkDirectionalShadows();
    RenderScene            scene;
    auto&                  ids = scene.getInstanceIdAllocator();
    const GameObjectPartId axis {0xFFAA, 0xFFAA};
    ids.allocGuid(axis);
    auto addMesh = [&](GameObjectPartId part, const Transform& transform, const AxisAlignedBox& bounds) {
        auto& entity          = scene.getOrCreateEntity(part);
        entity.setGeometry(transform.getMatrix(), bounds);
        return entity.m_instance_id;
    };

    const AxisAlignedBox box {Vector3::ZERO, {1.f, 2.f, 1.f}};
    const auto           first = addMesh({0, 0}, {{-5.f, 2.f, 1.f}, Quaternion::IDENTITY, Vector3::UNIT_SCALE}, box);
    const auto           other = addMesh({1, 0}, {{100.f, 0.f, 0.f}, Quaternion::IDENTITY, Vector3::UNIT_SCALE}, box);
    const Quaternion     turn(Radian(Degree(90.f)), Vector3::UNIT_Z);
    const auto           last = addMesh({0, 4}, {{2.f, 4.f, 5.f}, turn, {-3.f, 2.f, 1.f}}, box);
    addMesh({0, 9}, {}, {}); // Empty bounds are possible before mesh data is available.

    if (scene.getGObjectIDByMeshID(0) != k_invalid_gobject_id ||
        scene.getGObjectIDByMeshID(9999) != k_invalid_gobject_id || scene.getGObjectIDByMeshID(first) != 0)
        throw std::runtime_error("Picking the background must not select object zero");
    const auto bounds = scene.getObjectWorldBounds(0);
    if (!bounds || bounds->getMinCorner().distance({-6.f, 0.f, 0.f}) > 0.001f ||
        bounds->getMaxCorner().distance({6.f, 7.f, 6.f}) > 0.001f || scene.getObjectWorldBounds(99))
        throw std::runtime_error("World bounds must include each transformed part of just one object");

    auto& moved = scene.getOrCreateEntity({1, 0});
    moved.setModelMatrix(Matrix4x4::getTrans({8.f, 0.f, 0.f}));
    const auto updated = scene.getObjectWorldBounds(1);
    if (!updated || updated->getMinCorner().x != 7.f)
        throw std::runtime_error("Moved mesh retained stale world bounds");
    moved.setGeometry(moved.modelMatrix(), {});
    if (scene.getObjectWorldBounds(1))
        throw std::runtime_error("Empty replacement mesh retained old world bounds");

    scene.deleteEntityByGObjectID(0);
    scene.deleteEntityByGObjectID(0);
    if (scene.m_render_entities.size() != 1 || scene.m_render_entities.front().m_instance_id != other ||
        scene.getGObjectIDByMeshID(other) != 1 || scene.getGObjectIDByMeshID(first) != k_invalid_gobject_id ||
        scene.getGObjectIDByMeshID(last) != k_invalid_gobject_id || scene.getObjectWorldBounds(0) ||
        ids.hasElement({0, 0}) || ids.hasElement({0, 4}) || ids.hasElement({0, 9}))
        throw std::runtime_error("Deletion left a mesh, selection mapping or instance ID behind");

    const auto reused = addMesh({2, 0}, {}, box);
    if (reused != first || scene.getGObjectIDByMeshID(reused) != 2)
        throw std::runtime_error("Reused mesh ID resolves to the wrong object");
    if (&scene.getOrCreateEntity({1, 0}) != &scene.m_render_entities.front())
        throw std::runtime_error("Revisiting a part did not update its compacted slot");
    const auto survivor = addMesh({3, 0}, {}, box);
    scene.deleteEntities({1, 2});
    if (scene.m_render_entities.size() != 1 || scene.getOrCreateEntity({3, 0}).m_instance_id != survivor ||
        scene.getGObjectIDByMeshID(reused) != k_invalid_gobject_id || ids.hasElement({1, 0}) || ids.hasElement({2, 0}))
        throw std::runtime_error("Batch deletion did not repair the remaining instance indices");
    scene.clearForLevelReloading();
    if (!scene.m_render_entities.empty() || scene.getGObjectIDByMeshID(other) != k_invalid_gobject_id ||
        ids.hasElement({3, 0}) || !ids.hasElement(axis))
        throw std::runtime_error("Reload must discard level instances and retain the editor gizmo");
    scene.clear();
    if (ids.hasElement(axis) || scene.getOrCreateEntity({1, 0}).m_instance_id != 1)
        throw std::runtime_error("Clearing the scene did not release editor IDs");
}
