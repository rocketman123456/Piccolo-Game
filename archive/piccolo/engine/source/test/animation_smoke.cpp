#include "editor/include/animation_edit.h"
#include "editor/source/animation_machine_panel.h"
#include "editor/include/scene_history.h"
#include "runtime/function/behavior/behavior_registry.h"
#include <imgui_internal.h>
#include "editor/include/asset_reload.h"
#include "runtime/core/meta/reflection/reflection_register.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/animation/animation_system.h"
#include "runtime/function/animation/skeleton.h"
#include "runtime/function/animation/utilities.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/engine.h"
#include "runtime/function/framework/component/lua/lua_component.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>

using namespace Piccolo;

static void checkContacts(const AnimationComponentRes& res, const std::string& path)
{
    std::ofstream(path) << R"lua(
        contacts = ''
        function on_footstep(side, gait, landed)
            assert(gait > 0 and not landed)
            contacts = contacts .. side
        end
        function on_interact(id, open)
            return contacts == id
        end
    )lua";
    auto registry = std::make_shared<entt::registry>();
    const auto entity = registry->create();
    auto object = std::make_shared<GObject>(registry, entity);
    auto& animation = registry->emplace<AnimationComponent>(entity);
    Serializer::read(Json::object {{"animation_res", Serializer::write(res)}}, animation);
    animation.postLoadResource(object);
    auto& lua = registry->emplace<LuaComponent>(entity);
    Serializer::read(Json::object {{"script_file", path}}, lua);
    lua.postLoadResource(object);
    std::filesystem::remove(path);
    g_is_editor_mode = true;
    animation.setLocomotionRatio(1.f);
    animation.seek(.25f);
    animation.tick(.25f);
    g_is_editor_mode = false;
    animation.seek(.25f);
    animation.tick(.25f);
    animation.tick(.5f);
    animation.seek(1.f);
    animation.tick(.125f);
    animation.tick(1.5f);
    if (!lua.interact("rightleftright", false))
        throw std::runtime_error("Incorrect step order, repeated wrap, preview sound or stale steps after a hitch");
}

static void checkAnimationEdits(const AnimationComponentRes& res, const BoneBlendMask& mask, const std::string& base)
{
    Level level;
    ObjectInstanceRes instance;
    instance.m_definition = base + ".object.json";
    std::ofstream(instance.m_definition) << R"({"components":[]})";
    instance.m_instanced_components.emplace_back(Json::object {
        {"$typeName", "AnimationComponent"}, {"$context", Json::object {{"animation_res", Serializer::write(res)}}}});
    auto id = level.createObject(instance);
    std::filesystem::remove(instance.m_definition);
    auto object = level.getGObjectByID(id).lock();
    auto* animation = object ? object->tryGetComponent(AnimationComponent) : nullptr;
    if (!animation)
        throw std::runtime_error("Could not create animation edit fixture");
    const auto saved = Serializer::write(*animation);
    animation->setPaused(true);
    animation->setPlaybackSpeed(-2.f);
    animation->soloLayer(1);
    animation->seek(.75f);
    std::string error;
    using Timing = AnimationEdit::Timing;
    AnimationEdit drag {Timing {0, {2.f, 1.f, 0.f}, {3.f, 1.f, 0.f}}};
    if (drag.merge({Timing {1, {1.f, 1.f, .25f}, {4.f, 1.f, .25f}}}) ||
        !drag.merge({Timing {0, {3.f, 1.f, 0.f}, {4.f, 1.f, 0.f}}}) ||
        !drag.apply(level, id, true, error) || animation->resource().blend_state.blend_clip_file_length[0] != 4.f ||
        !drag.apply(level, id, false, error) || Serializer::write(*animation) != saved ||
        animation->soloLayer() != 1 || animation->layers()[1].phase != .75f)
        throw std::runtime_error("Layer drag merged unrelated layers, lost an endpoint or reset preview");

    AnimationEdit start {AnimationEdit::Start {res.frame_position, 1.f}};
    if (!start.apply(level, id, true, error) || animation->layers()[0].phase != 1.f ||
        !start.apply(level, id, false, error) || animation->layers()[0].phase != res.frame_position ||
        !start.merge({AnimationEdit::Start {1.f, res.frame_position}}) || !start.empty())
        throw std::runtime_error("Start edit lost the last frame or failed to cancel a drag");

    auto updated = res.blend_state;
    updated.clip_count = 3;
    const auto path = base + ".replacement.skeleton_mask.json";
    updated.blend_mask_file_path[2] = path;
    AnimationEdit blend {AnimationEdit::Blend {{res.blend_state, false}, {std::move(updated), true}}};
    const auto revision = animation->poseRevision();
    if (blend.apply(level, id, true, error) || error.empty() || Serializer::write(*animation) != saved ||
        animation->poseRevision() != revision)
        throw std::runtime_error("Failed animation replay replaced the active layers or pose");
    if (!g_runtime_global_context.m_asset_manager->saveAsset(mask, path) || !blend.apply(level, id, true, error) ||
        !error.empty() || !animation->locomotionEnabled() || animation->layers()[1].phase != animation->layers()[2].phase)
        throw std::runtime_error("Animation replay did not recover after restoring the mask");
    const auto oldMask = animation->layers()[2].mask;
    std::filesystem::remove(path);
    if (reloadSceneAssets(level, {path}).empty() || animation->layers()[2].mask != oldMask ||
        !animation->paused() || animation->playbackSpeed() != -2.f)
        throw std::runtime_error("Failed reload lost active layers or playback state");
    auto changedMask = mask;
    changedMask.enabled[0] = !changedMask.enabled[0];
    if (!g_runtime_global_context.m_asset_manager->saveAsset(changedMask, path) ||
        !reloadSceneAssets(level, {path}).empty() || animation->layers()[2].mask->enabled != changedMask.enabled ||
        animation->layers()[2].mask == oldMask || !animation->paused())
        throw std::runtime_error("Same-path mask replacement did not reach the live preview");
    std::filesystem::remove(path);
    if (!blend.apply(level, id, false, error) || Serializer::write(*animation) != saved ||
        animation->layers().size() != 2 || !animation->paused() || animation->playbackSpeed() != -2.f)
        throw std::runtime_error("Blend undo lost unused serialized entries or changed preview playback");
    animation->resetPlayback();
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {800, 700};
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.Fonts->AddFontDefault();
    auto panel = [&] {
        ImGui::NewFrame();
        ImGui::SetNextWindowSize({540, 620});
        ImGui::Begin("States");
        auto edit = drawAnimationMachine(*animation);
        ImGui::End();
        ImGui::Render();
        return edit;
    };
    panel(); panel();
    ImGui::ActivateItemByID(ImGui::FindWindowByName("States")->GetID("Create state machine"));
    const auto create = panel();
    if (!create) throw std::runtime_error("Could not create a state machine from active layers");
    AnimationEdit machineEdit {*create};
    SceneHistory history;
    if (!machineEdit.apply(level, id, true, error)) throw std::runtime_error(error);
    history.record(history.target(id), "Machine", 0, machineEdit);
    panel(); panel();
    ImGui::DestroyContext();
    if (!history.replay(level, false, id, error) || animation->machineEnabled() || Serializer::write(*animation) != saved ||
        !history.replay(level, true, id, error) || animation->currentState() != 0)
        throw std::runtime_error("Animation graph creation did not round trip through scene history");
    const auto graph = animation->resource().state_machine;
    const auto authored = Serializer::write(*animation);
    if (graph.states.size() != 2 || graph.transitions.size() != 2 || animation->setParameter("unknown", 1.f) ||
        animation->setParameter("active", std::numeric_limits<float>::infinity()))
        throw std::runtime_error("Invalid state parameter changed playback");
    const auto& behavior = BehaviorRegistry::instance();
    const auto* action = behavior.action("set_animation_parameter");
    Json::object flags;
    if (!action || !action->run(behavior.presets()["actions"]["set_animation_parameter"], {level, *object, BehaviorEvent{}}, flags))
        throw std::runtime_error("Behavior did not set the animation parameter");
    animation->tick(.075f);
    const auto& layers = animation->layers();
    const auto x = Matrix4x4(animation->getResult().node[0].transform).m_mat[0][3];
    if (animation->currentState() != 1 || animation->previousState() != 0 || std::abs(layers[1].gain - .5f) > .0001f ||
        std::abs(x - (layers[0].phase + layers[1].phase)) > .0001f)
        throw std::runtime_error("State transition did not crossfade both sampled joint positions");
    animation->setPaused(true);
    animation->tick(1.f);
    if (animation->transitionProgress() != .5f) throw std::runtime_error("Paused transition advanced");
    animation->setPaused(false);
    animation->tick(.075f);
    if (animation->previousState() != -1 || layers[1].gain != 1 || Serializer::write(*animation) != authored)
        throw std::runtime_error("Transition did not finish or changed authored data");
    auto invalid = graph;
    invalid.transitions.front().to = 17;
    if (animation->setMachine(invalid, error) || animation->currentState() != 1 || error.empty())
        throw std::runtime_error("Invalid transition replaced a running state machine");
    invalid = graph;
    invalid.states[0].layer = 2;
    if (animation->setMachine(invalid, error)) throw std::runtime_error("Unused layer accepted as an active state");
    invalid = graph;
    invalid.states[1].name = invalid.states[0].name;
    if (animation->setMachine(invalid, error)) throw std::runtime_error("Duplicate state accepted");
    AnimationComponent roundtrip;
    Serializer::read(authored, roundtrip);
    roundtrip.postLoadResource({});
    if (roundtrip.currentState() != 0 || roundtrip.parameter("active") != 0 || !(roundtrip.resource().state_machine == graph))
        throw std::runtime_error("Animation graph did not reload independently of play state");
    auto instant = graph;
    instant.transitions.front() = {0, 1, "time", ">=", .25f, 0.f};
    if (!roundtrip.setMachine(instant, error)) throw std::runtime_error(error);
    roundtrip.tick(.125f);
    if (roundtrip.currentState() != 0) throw std::runtime_error("Exit before minimum state time");
    roundtrip.tick(.125f);
    if (roundtrip.currentState() != 1 || roundtrip.previousState() != -1 || roundtrip.layers()[1].gain != 1.f)
        throw std::runtime_error("Zero-duration transition did not cut on the threshold");
    auto missing = k_invalid_gobject_id;
    if (drag.apply(level, missing, true, error) || error.empty())
        throw std::runtime_error("Animation replay accepted a missing target");
}

static void checkPlayback(const SkeletonData& rig, const AnimationClip& clip)
{
    auto& assets = *g_runtime_global_context.m_asset_manager;
    const auto base = (std::filesystem::temp_directory_path() /
                       ("piccolo-pose-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))).string();
    AnimationComponentRes res;
    res.skeleton_file_path = base + ".skeleton.json";
    res.frame_position = .125f;
    AnimationAsset asset;
    asset.clip_data = clip;
    auto& channel = asset.clip_data.node_channels.front();
    channel.rotation_keys.clear();
    channel.scaling_keys.clear();
    AnimSkelMap map;
    map.convert = {0};
    BoneBlendMask mask;
    mask.skeleton_file_path = res.skeleton_file_path;
    mask.enabled = {1};
    auto& state = res.blend_state;
    state.clip_count = 2;
    state.blend_clip_file_path.assign(3, base + ".animation_clip.json");
    state.blend_clip_file_length = {2.f, 1.f, .5f};
    state.blend_weight = {1.f, 1.f, 1.f};
    state.blend_ratio = {0.f, .25f, 0.f};
    state.blend_anim_skel_map_path.assign(3, base + ".skeleton_map.json");
    state.blend_mask_file_path.assign(3, base + ".skeleton_mask.json");
    if (!assets.saveAsset(rig, res.skeleton_file_path) || !assets.saveAsset(asset, state.blend_clip_file_path[0]) ||
        !assets.saveAsset(map, state.blend_anim_skel_map_path[0]) || !assets.saveAsset(mask, state.blend_mask_file_path[0]))
        throw std::runtime_error("Could not write playback fixtures");
    auto invalidRig = rig;
    invalidRig.bones_map[0].parent_index = 1;
    const auto invalidPath = base + ".invalid.skeleton.json";
    if (!assets.saveAsset(invalidRig, invalidPath) || AnimationManager::tryLoadSkeleton(invalidPath))
        throw std::runtime_error("Forward bone parent accepted");
    std::filesystem::remove(invalidPath);
    AnimationComponent animation;
    Serializer::read(Json::object {{"animation_res", Serializer::write(res)}}, animation);
    if (!animation.validateResource())
        throw std::runtime_error("Valid layers rejected");
    animation.postLoadResource({});
    std::filesystem::remove(res.skeleton_file_path);
    std::filesystem::remove(state.blend_clip_file_path[0]);
    std::filesystem::remove(state.blend_anim_skel_map_path[0]);
    std::filesystem::remove(state.blend_mask_file_path[0]);
    const auto saved = Serializer::write(animation);
    auto expect = [&](float x) {
        const auto& nodes = animation.getResult().node;
        if (nodes.size() != 1 || !(std::abs(Matrix4x4(nodes[0].transform).m_mat[0][3] - x) < .0001f))
            throw std::runtime_error("Incorrect sampled translation, expected " + std::to_string(x));
    };
    expect(.5f);
    animation.tick(.25f);
    expect(.875f); // Two independent phases: .25 and .625, translated by 2 units per cycle.
    animation.setPaused(true);
    animation.seek(1.f);
    const auto revision = animation.poseRevision();
    animation.tick(.5f);
    expect(2.f);
    if (revision != animation.poseRevision())
        throw std::runtime_error("Paused pose marked dirty");
    animation.soloLayer(1);
    animation.setPlaybackSpeed(-2.f);
    animation.setPaused(false);
    animation.tick(.625f);
    expect(1.5f);
    if (saved != Serializer::write(animation))
        throw std::runtime_error("Preview changed the authored animation");
    std::string error;
    state.blend_clip_file_length[0] = 0.f;
    if (animation.setBlend(state, false, error) || error.empty() || saved != Serializer::write(animation))
        throw std::runtime_error("Failed edit replaced the live blend");
    expect(1.5f);
    state.blend_clip_file_length[0] = 2.f;
    if (!animation.setBlend(state, false, error) || !error.empty())
        throw std::runtime_error("Could not recover after invalid duration");
    expect(1.5f);
    checkAnimationEdits(res, mask, base);
    mask.enabled.clear();
    auto incomplete = state;
    incomplete.blend_mask_file_path[1] = base + ".short.skeleton_mask.json";
    if (!assets.saveAsset(mask, incomplete.blend_mask_file_path[1]) || animation.setBlend(incomplete, false, error))
        throw std::runtime_error("Incomplete mask replaced a valid pose");
    std::filesystem::remove(incomplete.blend_mask_file_path[1]);
    expect(1.5f);
    auto truncated = state;
    truncated.blend_ratio.resize(1);
    if (animation.setBlend(truncated, false, error))
        throw std::runtime_error("Incomplete layer arrays accepted");
    if (animation.setBlend(state, true, error))
        throw std::runtime_error("Two-layer locomotion accepted");
    state.clip_count = 3;
    if (!animation.setBlend(state, true, error))
        throw std::runtime_error(error);
    checkContacts(animation.resource(), base + ".lua");
    animation.resetPlayback();
    animation.previewGait(1.5f);
    animation.seek(0.f);
    animation.tick(.25f);
    expect(.75f);
    if (animation.layers()[1].phase != animation.layers()[2].phase)
        throw std::runtime_error("Walk and run lost synchronization");
    animation.setPaused(true);
    animation.previewGait(.5f);
    expect(.5f);
    animation.setLayerTiming(0, 2.f, 0.f, 0.f);
    expect(.75f);
    animation.setStartPosition(.25f);
    expect(1.f);
    AnimationComponent restored;
    Serializer::read(Serializer::write(animation), restored);
    restored.postLoadResource({});
    if (restored.paused() || restored.gait() != 0.f || restored.resource().blend_state.blend_weight[0] != 0.f ||
        restored.resource().frame_position != .25f || restored.layers()[1].phase != .5f)
        throw std::runtime_error("Animation settings failed to round trip independently of preview");
}

static void checkParentPose()
{
    SkeletonData rig {};
    rig.is_flat = rig.in_topological_order = true;
    rig.bones_map.resize(2);
    auto& root = rig.bones_map[0];
    root.index = 0;
    root.parent_index = -1;
    root.binding_pose.m_rotation = Quaternion(0.f, 0.f, 0.f, 1.f);
    root.binding_pose.m_scale = Vector3(2.f, 1.f, 1.f);
    root.binding_pose.m_position = Vector3::UNIT_Y;
    auto& child = rig.bones_map[1];
    child.index = 1;
    child.parent_index = 0;
    child.binding_pose.m_position = Vector3::UNIT_X;

    Skeleton skeleton;
    skeleton.buildSkeleton(rig);
    BlendStateWithClipData state {};
    state.clip_count = 1;
    auto& clip = state.blend_clip.emplace_back();
    clip.total_frame = 1;
    auto& channel = clip.node_channels.emplace_back();
    channel.position_keys = {Vector3::UNIT_X};
    channel.scaling_keys = {Vector3(3.f, 1.f, 1.f)};
    channel.rotation_keys = {Quaternion(2.f, 0.f, 0.f, 0.f)};
    state.blend_anim_skel_map.emplace_back().convert = {0};
    state.blend_weight.emplace_back().blend_weight = {1.f, 0.f};
    state.blend_ratio = {0.f};
    skeleton.applyAnimation(state);
    const auto result = skeleton.outputAnimationResult();
    const Matrix4x4 matrix(result.node[1].transform);
    if (matrix.m_mat[0][3] != -5.f || matrix.m_mat[1][3] != 1.f || matrix.m_mat[0][0] != -6.f)
        throw std::runtime_error("Masked child did not inherit the animated parent transform");
    state.blend_weight[0].blend_weight[0] = 0.f;
    skeleton.applyAnimation(state);
    if (skeleton.getBones()[1]._getDerivedPosition() != Vector3(-2.f, 1.f, 0.f))
        throw std::runtime_error("Masked parent did not restore the bind transform of its child");
}

static void checkClipReload(const AnimationClip& clip)
{
    auto& context = g_runtime_global_context;
    const auto path = (std::filesystem::temp_directory_path() /
                       ("piccolo-clip-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
                        ".animation_clip.json")).string();
    if (AnimationManager::tryLoadAnimation(path))
        throw std::runtime_error("Missing clip was loaded");
    AnimationAsset asset;
    asset.clip_data = clip;
    if (!context.m_asset_manager->saveAsset(asset, path))
        throw std::runtime_error("Cannot create animation fixture");
    const auto old = AnimationManager::tryLoadAnimation(path);
    if (!old)
        throw std::runtime_error("Failed animation load poisoned the cache");
    ++asset.clip_data.total_frame;
    if (!context.m_asset_manager->saveAsset(asset, path))
        throw std::runtime_error("Cannot replace animation fixture");
    AnimationManager::clearCache();
    const auto fresh = AnimationManager::tryLoadAnimation(path);
    std::filesystem::remove(path);
    if (!fresh || fresh->total_frame != asset.clip_data.total_frame || old->total_frame != clip.total_frame)
        throw std::runtime_error("Reload missed the change or modified the active clip");
}

int main()
{
    checkParentPose();
    SkeletonData rig {};
    rig.is_flat = rig.in_topological_order = true;
    rig.bones_map.resize(1);
    rig.bones_map[0].index = 0;
    rig.bones_map[0].parent_index = std::numeric_limits<int>::max();
    Skeleton first, second;
    first.buildSkeleton(rig);
    second.buildSkeleton(rig);

    BlendStateWithClipData state {};
    state.clip_count = 3;
    for (int i = 0; i < 3; ++i)
    {
        auto& clip = state.blend_clip.emplace_back();
        clip.total_frame = 2;
        clip.node_count = 1;
        auto& channel = clip.node_channels.emplace_back();
        channel.position_keys = {Vector3::ZERO, Vector3::UNIT_X * (2.f * i)};
        channel.rotation_keys = {Quaternion::IDENTITY};
        channel.scaling_keys = {Vector3::UNIT_SCALE};
        state.blend_anim_skel_map.emplace_back().convert = {0};
        state.blend_ratio.push_back(0.5f);
        state.blend_weight.emplace_back().blend_weight = {i == 0 ? 0.f : 0.5f};
    }
    first.applyAnimation(state);
    state.blend_weight[1].blend_weight[0] = 0.f;
    second.applyAnimation(state);
    if (std::abs(first.getBones()[0]._getDerivedPosition().x - 1.5f) > 0.001f ||
        std::abs(second.getBones()[0]._getDerivedPosition().x - 2.f) > 0.001f)
        throw std::runtime_error("Independent poses or interpolation failed");

    AnimationResult output;
    first.outputAnimationResult(output);
    if (output.node.size() != 1 || output.node[0].index != 1 ||
        std::abs(Matrix4x4(output.node[0].transform).m_mat[0][3] - 1.5f) > 0.001f)
        throw std::runtime_error("Wrong skinned joint or transform");
    first.resetSkeleton();
    if (first.getBones()[0]._getDerivedPosition() != Vector3::ZERO)
        throw std::runtime_error("Reset retained a previous derived pose");
    Bone bones[1];
    std::vector<std::shared_ptr<RawBone>> raw {std::make_shared<RawBone>()};
    if (find_by_index(bones, -1, 1, true) || find_by_index(raw, -1, true) || find_by_index(raw, 1, true) ||
        find_by_index(raw, 0, true) != raw.front())
        throw std::runtime_error("Invalid flat bone lookup");
    first.applyAnimation(state);
    state.blend_weight[2].blend_weight[0] = 0.f;
    first.applyAnimation(state);
    first.outputAnimationResult(output);
    if (output.node.size() != 1 || std::abs(Matrix4x4(output.node[0].transform).m_mat[0][3]) > 0.001f)
        throw std::runtime_error("Masked pose retained a previous frame");
    first.buildSkeleton({});
    first.outputAnimationResult(output);
    if (!output.node.empty() || first.getBonesCount() != 0)
        throw std::runtime_error("Failed rebuild retained stale joints");
    auto& context = g_runtime_global_context;
    context.m_logger_system = std::make_shared<LogSystem>();
    context.m_config_manager = std::make_shared<ConfigManager>();
    context.m_asset_manager = std::make_shared<AssetManager>();
    Reflection::TypeMetaRegister::metaRegister();
    checkPlayback(rig, state.blend_clip[1]);
    Reflection::TypeMetaRegister::metaUnregister();
    checkClipReload(state.blend_clip[1]);
    context.m_logger_system.reset();
}
