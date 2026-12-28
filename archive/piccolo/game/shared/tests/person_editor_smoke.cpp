#include "person_editor.h"
#include "editor_job.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_resource_base.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"
#include <imgui_internal.h>
#include <chrono>
#include <fstream>
#include <stdexcept>

namespace fs = std::filesystem;

// Two intersecting panels have equal average depth. Neither may cover the other in full.
static void checkOcclusion(const fs::path& rig)
{
    auto read = [&](const char* name) {
        std::ifstream stream(rig / name);
        std::string error;
        return Json::parse(std::string(std::istreambuf_iterator<char>(stream), {}), error);
    };
    const Json clip = Json::object {{"duration", 1}, {"clip", read("idle.animation_clip.json")["clip_data"]}};
    const auto plane = [](int color, double slope) {
        return Json::array {color, 0, slope, -1, 0, -.3, -slope, .5, .3, slope, .5,
                            .3, slope, 1.6, -.3, -slope, 1.6};
    };
    Narusaka::PersonPreview preview;
    if (!preview.load(Json::object {{"skeleton", read("Ritsu.skeleton.json")}, {"scale", 1},
                                    {"clips", Json::array {clip, clip, clip}},
                                    {"faces", Json::array {plane(0xff0000, .15), plane(0x00ff00, -.15)}}}))
        throw std::runtime_error("Could not load crossing panels");
    auto& io = ImGui::GetIO();
    auto frame = [&] {
        ImGui::NewFrame();
        ImGui::SetNextWindowPos({0, 0});
        ImGui::SetNextWindowSize({320, 420});
        ImGui::Begin("Depth", nullptr, ImGuiWindowFlags_NoDecoration);
        preview.draw("", 180);
        auto* list = ImGui::GetWindowDrawList();
        ImGui::End();
        ImGui::Render();
        // Resolve the topmost triangle at two points inside the overlap, independent of submission order.
        auto sample = [&](float x) {
            const ImVec2 point {x, 190.5f};
            for (int i = list->IdxBuffer.Size - 3; i >= 0; i -= 3)
            {
                const auto& a = list->VtxBuffer[list->IdxBuffer[i]];
                const auto& b = list->VtxBuffer[list->IdxBuffer[i + 1]];
                const auto& c = list->VtxBuffer[list->IdxBuffer[i + 2]];
                if (ImTriangleContainsPoint(a.pos, b.pos, c.pos, point)) return a.col;
            }
            return 0u;
        };
        const unsigned left = sample(147.5f), right = sample(172.5f);
        if ((left & 255) < 100 || (left & 0xff00) || (right & 255) || ((right >> 8) & 255) < 100)
            throw std::runtime_error("Intersecting surfaces swapped or hid each other during rotation");
    };
    io.AddMousePosEvent(160, 190);
    frame();
    frame();
    io.AddMouseButtonEvent(0, true);
    frame();
    for (int i = 1; i <= 38; ++i)
    {
        io.AddMousePosEvent(160.f + i, 190);
        frame();
    }
    io.AddMouseButtonEvent(0, false);
    frame();
}

int main(int argc, char** argv)
{
    if (argc != 2)
        return 1;
    const fs::path game = argv[1];
    const auto root = fs::temp_directory_path() /
                      ("studio-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(root / "asset/objects/narusaka");
    fs::copy(game / "tools", root / "tools", fs::copy_options::recursive);
    fs::copy(game / "data", root / "data", fs::copy_options::recursive);
    fs::copy(game / "asset/people", root / "asset/people", fs::copy_options::recursive);
    fs::copy(game / "asset/animals", root / "asset/animals", fs::copy_options::recursive);
    const fs::path player = "asset/objects/narusaka/Ritsu.object.json";
    fs::copy_file(game / player, root / player);
    const fs::path rig = "asset/objects/narusaka";
    fs::create_directories(root / "runtime" / rig);
    for (const auto& entry : fs::directory_iterator(game / rig))
    {
        const auto& path = entry.path();
        if (path.stem().extension() == ".animation_clip" || path.filename().string().find("Ritsu.skeleton") == 0 ||
            path.filename().string().find("Quadruped.skeleton") == 0)
        {
            fs::copy_file(path, root / rig / path.filename());
            fs::copy_file(path, root / "runtime" / rig / path.filename());
        }
    }
    const auto recipe = root / "asset/people/Nao.person.json";
    std::ifstream input(recipe);
    std::string error;
    auto custom = Json::parse(std::string(std::istreambuf_iterator<char>(input), {}), error).object_items();
    custom["gait"] = "formal";
    custom["action"] = "bow";
    custom["height"] = 162;
    custom["outfit"] = "hoodie";
    custom["bottom"] = "shorts";
    custom["gender"] = "neutral";
    std::ofstream(recipe) << Json(custom).dump();
    std::ofstream(root / "test.ini") << "BinaryRootFolder=runtime\nAssetFolder=asset\n";
    auto& config = Piccolo::g_runtime_global_context.m_config_manager;
    config = std::make_shared<Piccolo::ConfigManager>();
    config->initialize(root / "test.ini");

    // Only ImGui's in-memory context: no GLFW, OS window, GPU, clipboard or desktop input.
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
    io.DisplaySize = {670,445};
    io.Fonts->AddFontDefault();
    unsigned char* pixels;
    int w,h;
    io.Fonts->GetTexDataAsRGBA32(&pixels,&w,&h);
    checkOcclusion(root / rig);
    Narusaka::PersonEditor panel(root);
    Narusaka::PersonEditor animals(root, Narusaka::PersonEditor::Kind::Animal);
    bool published = false;
    auto frame = [&] {
        ImGui::NewFrame();
        const auto dock = ImGui::DockSpaceOverViewport();
        ImGui::SetNextWindowDockID(dock,ImGuiCond_FirstUseEver);
        ImGui::Begin("Scene");
        ImGui::End();
        published |= panel.draw(dock);
        published |= animals.draw(dock);
        if (ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))
            throw std::runtime_error("Unexpected popup while editing a person");
        ImGui::Render();
    };
    frame();
    if (panel.visible() || ImGui::FindWindowByName("Character Studio"))
        throw std::runtime_error("Studio opened without a request");
    panel.openAsset("asset/objects/narusaka/Nao.object.json");
    frame();
    frame();
    frame();
    auto* studio = ImGui::FindWindowByName("Character Studio");
    auto* scene = ImGui::FindWindowByName("Scene");
    if (!panel.visible() || !studio || !panel.previewReady() || !studio->DockTabIsVisible || !studio->DockId || studio->DockId!=scene->DockId)
        throw std::runtime_error("Character studio did not open as a docked tab with a model");
    auto child = [&](ImGuiWindow* parent, const char* id) -> ImGuiWindow* {
        for (auto* window : ImGui::GetCurrentContext()->Windows)
            if (window->ParentWindow == parent && std::string(window->Name).find(id) != std::string::npos && window->Active)
                return window;
        throw std::runtime_error("Missing active character panel");
    };
    auto activate = [&](ImGuiWindow* window, const char* name) {
        ImGui::ActivateItemByID(window->GetID(name));
        frame();
        frame();
    };
    auto* model = child(studio, "##model");
    auto* look = child(studio, "##look");
    // Track the bright eye highlights, not the sign of the internal camera angle.
    activate(model, "正面");
    const auto center = model->Rect().GetCenter();
    auto eyes = [&] {
        float total = 0;
        int count = 0;
        for (const auto& v : model->DrawList->VtxBuffer)
        {
            if (v.pos.y < model->Pos.y + model->Size.y * .23f || v.pos.y > center.y ||
                (v.col & 255) < 205 || ((v.col >> 8) & 255) < 205 || ((v.col >> 16) & 255) < 205)
                continue;
            total += v.pos.x;
            ++count;
        }
        if (!count) throw std::runtime_error("No eye highlights in face preview");
        return total / count;
    };
    const float front = eyes();
    io.AddMousePosEvent(center.x, center.y);
    frame();
    io.AddMouseButtonEvent(0, true);
    frame();
    io.AddMousePosEvent(center.x + 20, center.y);
    frame();
    if (eyes() <= front) throw std::runtime_error("Face did not follow right drag");
    io.AddMousePosEvent(center.x - 20, center.y);
    frame();
    if (eyes() >= front || panel.dirty()) throw std::runtime_error("Left drag did not rotate the preview only");
    io.AddMouseButtonEvent(0, false);
    frame();
    activate(model, "跑步");
    auto modelSignature = [&] {
        double sum = 0;
        for (const auto& vertex : model->DrawList->VtxBuffer)
            sum += vertex.pos.x * vertex.pos.y;
        return sum;
    };
    const auto moving = modelSignature();
    frame();
    if (moving == modelSignature() || panel.dirty())
        throw std::runtime_error("Preview failed to animate independently of edits");
    activate(model, "###play");
    const auto paused = modelSignature();
    frame();
    if (modelSignature() != paused || panel.dirty())
        throw std::runtime_error("Paused animation drifted or changed the character");
    activate(child(look, "##fields"), "女");
    if (!panel.dirty() || !panel.previewReady())
        throw std::runtime_error("Gender change did not produce an editable preview");
    activate(studio, "撤销");
    if (panel.dirty()) throw std::runtime_error("Undo did not restore the old gender");
    ImGui::ActivateItemByID(studio->GetID("##name"));
    frame();
    io.AddInputCharactersUTF8("Copy");
    frame();
    if (!panel.dirty())
        throw std::runtime_error("Editing a name did not create a draft");
    ImGui::ClearActiveID();
    ImGui::ActivateItemByID(studio->GetID("撤销"));
    frame();
    if (panel.dirty() || !panel.previewReady())
        throw std::runtime_error("Undo failed to restore the character draft");
    ImGui::ActivateItemByID(studio->GetID("重做"));
    frame();
    if (!panel.dirty())
        throw std::runtime_error("Redo failed to restore the pending Save As");
    ImGui::SetWindowFocus("Scene");
    frame();
    frame();
    if (!scene->DockTabIsVisible || !panel.dirty())
        throw std::runtime_error("Draft lost or scene tab blocked");
    ImGui::SetWindowFocus("Character Studio");
    frame();
    frame();
    ImGui::ActivateItemByID(studio->GetID("###publish"));
    frame();
    const auto person = root / "asset/people/Copy.person.json";
    if (!published || panel.dirty() || !fs::is_regular_file(person) ||
        !fs::is_regular_file(root / "runtime/asset/objects/narusaka/Copy.mesh_bind.json"))
        throw std::runtime_error("Save As failed in character studio");
    Piccolo::g_runtime_global_context.m_logger_system = std::make_shared<Piccolo::LogSystem>();
    auto& assets = Piccolo::g_runtime_global_context.m_asset_manager;
    assets = std::make_shared<Piccolo::AssetManager>();
    Json saved;
    if (!assets->loadJson("asset/people/Copy.person.json", saved) || saved["gender"] != "neutral" ||
        saved["height"].int_value() != 162 || saved["bottom"] != "shorts" || saved["action"] != "bow")
        throw std::runtime_error("Save As lost character settings");
    Json object;
    if (!assets->loadJson("asset/objects/narusaka/Copy.object.json", object))
        throw std::runtime_error("Cannot open published character");
    Piccolo::AnimationComponentRes animation;
    for (const auto& component : object["components"].array_items())
        if (component["$typeName"] == "AnimationComponent")
            Piccolo::Serializer::read(component["$context"]["animation_res"], animation);
    std::vector<Piccolo::AnimationLayer> layers;
    if (!animation.locomotion || !Piccolo::AnimationManager::loadBlendLayers(animation.blend_state,
            animation.skeleton_file_path, true, error, &layers))
        throw std::runtime_error("Published animation set cannot play: " + error);
    Piccolo::AxisAlignedBox bounds;
    const auto mesh = Piccolo::RenderResourceBase::loadMeshData(*assets, {"asset/objects/narusaka/Copy.mesh_bind.json"}, bounds);
    if (!mesh.m_skeleton_binding_buffer || bounds.getHalfExtent().z < .7f)
        throw std::runtime_error("Edited outfit did not publish a complete skinned mesh");
    Piccolo::AnimationManager::clearCache();
    assets.reset();
    Piccolo::g_runtime_global_context.m_logger_system.reset();
    panel.openAsset("asset/people/Copy.person.json");
    io.DisplaySize = {286,445};
    frame();
    frame();
    if (!panel.previewReady() || !studio->DockTabIsVisible)
        throw std::runtime_error("Could not reopen the saved character in a narrow dock");
    panel.requestClose();
    frame();
    frame();
    if (panel.visible() || studio->Active) throw std::runtime_error("Window menu did not close Character Studio");
    io.DisplaySize = {760, 540};
    published = false;
    animals.openAsset("asset/objects/narusaka/Dog.object.json");
    frame();
    frame();
    frame();
    studio = ImGui::FindWindowByName("Animal Studio");
    if (!studio || !studio->DockTabIsVisible || !animals.previewReady())
        throw std::runtime_error("Animal Studio failed to preview a market dog");
    model = child(studio, "##model");
    for (auto slot : {"行走", "跑步", "待机"})
    {
        activate(model, slot);
        const auto pose = modelSignature();
        for (int i = 0; i < 4; ++i) frame();
        if (pose == modelSignature() || animals.dirty()) throw std::runtime_error("Animal motion stopped");
    }
    const auto catalog = Narusaka::readAssetJson(root / "data/animals.json");
    const auto dog = Narusaka::readAssetJson(root / "asset/animals/Dog.animal.json");
    const auto& patterns = catalog["options"]["pattern"].array_items();
    const auto& pattern = patterns.at(patterns.at(0) == dog["pattern"] ? 1 : 0);
    activate(child(child(studio, "##look"), "##fields"), catalog["labels"][pattern.string_value()].string_value().c_str());
    if (!animals.dirty() || !animals.previewReady()) throw std::runtime_error("Cannot edit the dog coat");
    activate(studio, "撤销");
    if (animals.dirty()) throw std::runtime_error("Animal coat undo failed");
    ImGui::ActivateItemByID(studio->GetID("##name"));
    frame();
    io.AddInputCharactersUTF8("Puppy");
    frame();
    ImGui::ClearActiveID();
    activate(studio, "撤销");
    if (animals.dirty()) throw std::runtime_error("Animal undo failed");
    activate(studio, "重做");
    activate(child(child(studio, "##look"), "##fields"), catalog["labels"][pattern.string_value()].string_value().c_str());
    activate(studio, "###publish");
    if (!published || animals.dirty() || !fs::exists(root / "runtime/asset/objects/narusaka/Puppy.mesh_bind.json"))
        throw std::runtime_error("Animal Save As failed");
    const auto puppy = Narusaka::readAssetJson(root / "asset/animals/Puppy.animal.json");
    if (puppy["species"] != "dog" || puppy["pattern"] != pattern)
        throw std::runtime_error("Animal Save As lost species or pattern");
    animals.openAsset("asset/animals/Puppy.animal.json");
    frame();
    if (!animals.previewReady()) throw std::runtime_error("Published animal cannot be reopened");
    ImGui::DestroyContext();
    fs::remove_all(root);
}
