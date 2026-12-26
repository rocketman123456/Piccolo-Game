#include "test_world.h"
#include "game_runtime.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/render/render_resource.h"
#include "runtime/function/framework/level/level_debugger.h"
#include "runtime/function/render/debugdraw/debug_draw_group.h"
#include "runtime/function/render/render_debug_config.h"
#include <algorithm>
#include <fstream>
#include <iostream>

using namespace Piccolo;

static void checkStreetMaterials(const AssetManager& assets)
{
    RenderResource resources(assets);
    const std::string root = "asset/objects/narusaka/";
    MaterialSourceDesc source {root + "paint.png", root + "orm.png", root + "normal.png", root + "orm.png", ""};
    const auto decode = [&](const std::string& path, bool srgb) { return resources.loadTexture(path, srgb); };
    auto material = resolveMaterialTextures(source, decode);
    const auto& orm = material.m_metallic_roughness_texture;
    const auto& normal = material.m_normal_texture;
    if (!material.m_base_color_texture || material.m_base_color_texture->m_format != RHI_FORMAT_R8G8B8A8_SRGB ||
        !orm || !normal || orm->m_format != RHI_FORMAT_R8G8B8A8_UNORM || normal->m_format != RHI_FORMAT_R8G8B8A8_UNORM ||
        material.m_occlusion_texture != orm || material.m_emissive_texture)
        throw std::runtime_error("Street color/data map decoding failed");

    bool bareMetal = false, matte = false, smooth = false, cavity = false, relief = false;
    const auto* data = static_cast<const uint8_t*>(orm->m_pixels);
    for (size_t i = 0; i < orm->m_width * orm->m_height; ++i, data += 4)
    {
        bareMetal |= data[2] == 255;
        matte |= data[2] == 0 && data[1] > 190;
        smooth |= data[2] == 0 && data[1] < 80;
        cavity |= data[0] < 245;
    }
    const auto* normals = static_cast<const uint8_t*>(normal->m_pixels);
    for (size_t i = 0; i < normal->m_width * normal->m_height && !relief; ++i, normals += 4)
        relief = std::abs(normals[0] - 128) > 8 || std::abs(normals[1] - 128) > 8;
    if (!bareMetal || !matte || !smooth || !cavity || !relief)
        throw std::runtime_error("Street materials lost metal, roughness contrast, occlusion or surface detail");

    source.m_occlusion_file = root + "black.png";
    source.m_emissive_file = root + "night.png";
    const auto separate = resolveMaterialTextures(source, decode);
    if (!separate.m_occlusion_texture || *static_cast<const uint8_t*>(separate.m_occlusion_texture->m_pixels) != 0 ||
        !separate.m_emissive_texture || separate.m_emissive_texture->m_format != RHI_FORMAT_R8G8B8A8_UNORM)
        throw std::runtime_error("Standalone occlusion or linear night emission was lost");
}

static void checkWindWeights(const AssetManager& assets, const std::string& file, bool cloth)
{
    AxisAlignedBox bounds;
    const auto mesh = RenderResourceBase::loadMeshData(assets, {assets.getFullPath("asset/objects/narusaka/"+file).string()}, bounds);
    const auto& buffer = mesh.m_static_mesh_data.m_vertex_buffer;
    const auto* vertices = static_cast<const MeshVertexDataDefinition*>(buffer->m_data);
    bool anchored = false, moving = false;
    for (size_t i=0; i<buffer->m_size/sizeof(*vertices); ++i)
    {
        const float w = vertices[i].wind;
        anchored |= w == 0;
        moving |= cloth ? w < 0 : w > 0;
    }
    if (!anchored || !moving) throw std::runtime_error("Lost wind anchors or displacement in " + file);
}

static void checkCollisionOverlay(Narusaka::Tests::TestWorld& world)
{
    using Mode = RenderDebugConfig::Collisions;
    auto& config = world.ctx.m_render_debug_config;
    config = std::make_shared<RenderDebugConfig>();
    auto cycle = [&] {
        for (int action : {GLFW_PRESS, GLFW_REPEAT, GLFW_RELEASE})
            world.ctx.m_input_system->onKey(GLFW_KEY_F7, 0, action, 0);
        return config->collisions;
    };
    Narusaka::StreetDemo demo(*world.level, world.level->getStoryUrl(), 1996);
    std::vector<CollisionDebugShape> shapes;
    world.scene->collectDebugShapes(shapes);
    if (std::count_if(shapes.begin(), shapes.end(), [](const auto& s) { return s.resident; }) != 5)
        throw std::runtime_error("Missing resident collision shapes");
    LevelDebugger debugger;
    DebugDrawGroup group;
    std::vector<DebugDrawVertex> vertices;
    for (Mode mode : {Mode::Wireframe, Mode::Solid, Mode::PhysicsOnly})
    {
        if (cycle() != mode) throw std::runtime_error("Collision toggle did not advance once per press");
        debugger.drawCollisions(*world.level, group, mode);
        group.removeDeadPrimitives(.016f);
        DebugDrawGroup frame;
        frame.mergeFrom(&group);
        frame.writeLineData(vertices, true);
        if (!vertices.empty()) throw std::runtime_error("Collision lines leaked into the editor UI");
        frame.writeTriangleData(vertices, true);
        if (!vertices.empty()) throw std::runtime_error("Collision faces leaked into the editor UI");
        frame.writeCollisionData(vertices, mode != Mode::Wireframe);
        AxisAlignedBox player;
        bool environment = false, resident = false;
        for (const auto& v : vertices)
        {
            if ((mode == Mode::PhysicsOnly && v.color.w != 1.f) || (mode == Mode::Solid && v.color.w >= 1.f))
                throw std::runtime_error("Collision opacity does not match the selected view");
            if (v.color.y > v.color.x && v.color.y > v.color.z) player.merge(v.pos);
            if (v.color.x > v.color.y) resident = true;
            if (v.color.z > v.color.y) environment = true;
        }
        if (!environment || !resident || std::abs(player.getMinCorner().z) > .001f ||
            std::abs(player.getMaxCorner().z - 2.f) > .001f)
            throw std::runtime_error("Collision view lost scene, residents or player capsule");
    }
    if (cycle() != Mode::Off) throw std::runtime_error("Cannot disable collision view");
}

int main(int argc, char** argv)
{
    if (argc != 2)
        return 1;
    Narusaka::Tests::TestWorld world(argv[1]);
    checkStreetMaterials(*world.ctx.m_asset_manager);
    checkWindWeights(*world.ctx.m_asset_manager,"QuayRoad.obj",true);
    checkWindWeights(*world.ctx.m_asset_manager,"NorthShrine.obj",false);
    auto& ctx = world.ctx;
    const auto& level = world.level;
    const auto& player = world.player;
    const auto& scene = world.scene;
    Narusaka::GameRuntime game;
    int openings = 0, closings = 0, inspections = 0;
    game.subscribe([&](const InteractionEvent& event) {
        if (event.target.empty())
            throw std::runtime_error("Missing interaction target");
        switch (event.kind)
        {
            case InteractionEvent::Kind::Opening: ++openings; break;
            case InteractionEvent::Kind::Closing: ++closings; break;
            case InteractionEvent::Kind::Inspect: ++inspections; break;
        }
    });
    const auto tick = [&](int frames) {
        for (int i = 0; i < frames; ++i)
        {
            level->tick(1.f / 60.f);
            game.afterWorldTick(*level);
        }
    };
    const auto press = [&](int key, int frames) {
        ctx.m_input_system->onKey(key, 0, GLFW_PRESS, 0);
        tick(frames);
        ctx.m_input_system->onKey(key, 0, GLFW_RELEASE, 0);
    };
    int count = 0;
    auto* animation = player->getObject().lock()->tryGetComponent(AnimationComponent);
    if (!animation)
        throw std::runtime_error("Player animation missing");
    animation->soloLayer(2);
    animation->setPlaybackSpeed(-1.f);
    animation->setPaused(true);
    tick(2);
    if (animation->paused() || animation->soloLayer() != -1 || animation->playbackSpeed() != 1.f)
        throw std::runtime_error("Editor preview leaked into gameplay");
    checkCollisionOverlay(world);
    press(GLFW_KEY_W, 30);
    if (player->getPosition().x < 0.25f)
        throw std::runtime_error("Forward movement failed");
    tick(30);
    for (const auto& pair : level->getAllGObjects())
    {
        const auto& obj = pair.second;
        if (obj->getName().find("SlidingDoor") != 0)
            continue;
        const auto start = obj->tryGetComponent(TransformComponent)->getPosition();
        const float side = start.y > 0 ? 1.f : -1.f;
        const auto check = [&](bool ok, const char* message) {
            if (!ok)
                throw std::runtime_error(obj->getName() + " " + message + " y=" + std::to_string(player->getPosition().y)
                                         + " prompt=" + level->getInteractionPrompt());
        };
        const auto face = [&](float sign) {
            const auto rotation = sign > 0 ? Quaternion(0,0,0,1) : Quaternion::IDENTITY;
            player->setRotation(rotation);
            player->getObject().lock()->tryGetComponent(TransformComponent)->setRotation(rotation);
        };
        const auto place = [&](float offset) {
            face(offset > 0 ? -side : side);
            Vector3 pos = start + Vector3(0, side * offset, 0);
            player->getObject().lock()->tryGetComponent(TransformComponent)->setPosition(pos);
            player->setPosition(pos);
            tick(2);
        };
        const auto shut = [&] {
            std::vector<PhysicsHitInfo> hits;
            return scene->raycast(start + Vector3(0, -side, 1), Vector3(0, side, 0), 2, hits);
        };
        place(-1.3f);
        check(shut() && level->getInteractionPrompt().find("[E]  Open") == 0, "initial state");
        press(GLFW_KEY_W, 60);
        check(side * (player->getPosition().y - start.y) < -0.3f, "crossed closed door");
        press(GLFW_KEY_E, 36);
        check(!shut(), "door still blocking");
        if (count == 0)
            check(openings == 1 && closings == 0, "one press must emit exactly one opening event");
        press(GLFW_KEY_W, 60);
        check(side * (player->getPosition().y - start.y) > .6f, "could not enter");
        check(level->getInteractionPrompt().empty(), "door behind player still focused");
        face(-side);
        tick(2);
        check(level->getInteractionPrompt().find("[E]  Close") == 0, "inside prompt");
        place(0);
        press(GLFW_KEY_E, 36);
        if (count == 0)
            tick(240);
        check(!shut(), "closed on character");
        place(1.2f);
        press(GLFW_KEY_E, 36);
        check(shut(), "inside close");
        press(GLFW_KEY_E, 36);
        press(GLFW_KEY_W, 92);
        check(side * (player->getPosition().y - start.y) < -.5f, "could not exit");
        place(-3.1f);
        check(level->getInteractionPrompt().empty(), "stale prompt");
        if (count == 0)
        {
            tick(240);
            check(shut(), "automatic close failed away from trigger");
            place(-1.3f);
            press(GLFW_KEY_E, 36);
            tick(185);
            place(0);
            tick(40);
            check(!shut(), "did not reopen when interrupted");
            place(-1.3f);
            tick(120);
            check(!shut(), "did not restart delay");
            tick(110);
            check(shut(), "did not close after clearance");
        }
        ++count;
    }
    player->setRotation(Quaternion::IDENTITY);
    player->setPosition(Vector3(39.f, -2.f, 0.f));
    tick(1);
    if (level->getInteractionPrompt().find("Next bus") == std::string::npos)
        throw std::runtime_error("Missing bus stop hint");
    player->setPosition(Vector3(39.f, -2.f, 0.f));
    press(GLFW_KEY_E, 1);
    if (inspections != 1 || closings < count)
        throw std::runtime_error("Missing interaction events");
    // Exit while a known door is moving, independently of iteration order.
    player->setRotation(Quaternion(0,0,0,1));
    player->setPosition(Vector3(5.f, 3.18f, 0.f));
    press(GLFW_KEY_E, 12);
    g_editor_tick_component_types.insert({"TransformComponent", "AnimationComponent", "MeshComponent"});
    g_is_editor_mode = true;
    tick(2);
    animation->setPaused(true);
    auto& submissions = ctx.m_render_system->getSwapContext().getLogicSwapData().m_game_object_resource_desc;
    auto playerSubmitted = [&] {
        submissions.reset();
        level->tick(.016f);
        return submissions && std::any_of(submissions->m_game_object_descs.begin(), submissions->m_game_object_descs.end(),
                                          [&](const auto& desc) { return desc.getId() == player->getObjectID(); });
    };
    if (playerSubmitted())
        throw std::runtime_error("Paused character resubmitted unchanged joints");
    animation->seek(.5f);
    if (!playerSubmitted() || playerSubmitted())
        throw std::runtime_error("Paused scrub must submit the new pose exactly once");
    for (const auto& pair : level->getAllGObjects())
    {
        if (pair.second->getName() == "SlidingDoorN5" &&
            std::abs(pair.second->tryGetComponent(TransformComponent)->getPosition().x - 5.f) > 0.001f)
            throw std::runtime_error("Preview changed the authored door position");
    }
    if (level->getCurrentActiveCharacter().lock()->getPosition().squaredLength() > 0.001f)
        throw std::runtime_error("Preview changed spawn");

    // Redirect both writes to a private test project, never the live level.
    namespace fs = std::filesystem;
    const auto root = fs::current_path() / "street-save-test";
    const auto source = root / "project" / level->getLevelResUrl();
    const auto published = root / "published" / level->getLevelResUrl();
    fs::create_directories(source.parent_path());
    fs::create_directories(published.parent_path());
    std::ofstream(source) << "{}";
    std::ofstream(root / "test.ini") << "BinaryRootFolder=published\n";
    ctx.m_config_manager->initialize(root / "test.ini");
    if (!level->save((root / "project").string()))
        throw std::runtime_error("Save and publish failed");
    auto read = [](const fs::path& file) {
        std::ifstream input(file);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    std::string error;
    const auto data = read(source);
    const auto saved = Json::parse(data, error);
    if (!error.empty() || data != read(published) || saved["objects"].array_items().size() != level->getAllGObjects().size() ||
        saved["triggers"].array_items().size() < count)
        throw std::runtime_error("Saved level did not round-trip");
    for (const auto& object : saved["objects"].array_items())
        if (object["name"].string_value() == "SlidingDoorN5" &&
            (object["instanced_components"].array_items().size() != 1 ||
             object["instanced_components"][0]["$context"]["transform"]["position"]["x"].number_value() != 5))
            throw std::runtime_error("Saved runtime pose or flattened prefab");
    ctx.m_config_manager->initialize(argv[1]);
    auto& manager = *ctx.m_world_manager;
    const auto original_story = level->getStoryUrl();
    if (!manager.switchLevel(published.string()))
        throw std::runtime_error("Cannot load renamed street after editor save");
    const auto copy = manager.getCurrentActiveLevel().lock();
    if (copy->getCurrentActiveCharacter().lock()->getObject().lock()->tryGetComponent(AnimationComponent)->paused())
        throw std::runtime_error("Saved level retained the preview pause");
    const auto settings = Narusaka::StreetSettings::fromLevel(*copy);
    if (copy->getTimeOfDay() != "day" || settings.can_switch_layer ||
        copy->getStoryUrl().empty() || settings.story_url != original_story ||
        Narusaka::StreetDemo(*copy, settings.story_url, 1996).state() != "start")
        throw std::runtime_error("Renamed street lost its day story");

    // Reload invalidates both the event array and the long bus prompt it owns.
    bool delivered = false, late = false;
    game.subscribe([&](const InteractionEvent& event) {
        if (event.kind != InteractionEvent::Kind::Inspect)
            return;
        game.subscribe([&](const InteractionEvent&) { late = true; });
        if (!manager.reloadCurrentLevel() || event.target.find("Next bus") == std::string::npos)
            throw std::runtime_error("Lost event during callback reload");
    });
    game.subscribe([&](const InteractionEvent& event) {
        delivered = event.kind == InteractionEvent::Kind::Inspect && event.target.find("Next bus") != std::string::npos;
    });
    g_is_editor_mode = false;
    copy->tick(.016f);
    copy->getCurrentActiveCharacter().lock()->setRotation(Quaternion::IDENTITY);
    copy->getCurrentActiveCharacter().lock()->setPosition({39.f, -2.f, 0.f});
    ctx.m_input_system->onKey(GLFW_KEY_E, 0, GLFW_PRESS, 0);
    copy->tick(.016f);
    ctx.m_input_system->onKey(GLFW_KEY_E, 0, GLFW_RELEASE, 0);
    game.afterWorldTick(*copy);
    if (!delivered || late || manager.getCurrentActiveLevel().lock() == copy)
        throw std::runtime_error("Wrong event or listener set across reload");
    std::cout << "Checked " << count << " doors" << std::endl;
    return count == 15 ? 0 : 3;
}
