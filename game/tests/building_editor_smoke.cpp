#include "building_editor.h"
#include "editor_job.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/config_manager/config_manager.h"
#include <imgui_internal.h>
#include <chrono>
#include <fstream>
#include <stdexcept>

namespace fs = std::filesystem;

int main(int argc, char** argv)
{
    if (argc != 2) return 1;
    const fs::path game = argv[1];
    const auto root = fs::temp_directory_path() /
                      ("building-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(root / "asset");
    fs::create_directories(root / "runtime/asset");
    for (const auto* dir : {"tools", "data", "asset/level"})
        fs::copy(game / dir, root / dir, fs::copy_options::recursive);
    fs::create_directories(root / "asset/rooms");
    fs::copy_file(game / "asset/rooms/catalog.json",root / "asset/rooms/catalog.json");
    std::ofstream(root / "test.ini") << "BinaryRootFolder=runtime\nAssetFolder=asset\n";
    auto& config = Piccolo::g_runtime_global_context.m_config_manager;
    config = std::make_shared<Piccolo::ConfigManager>();
    config->initialize(root / "test.ini");
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
    io.DisplaySize = {750,540};
    io.Fonts->AddFontDefault();
    unsigned char* pixels;
    int w,h;
    io.Fonts->GetTexDataAsRGBA32(&pixels,&w,&h);
    Narusaka::BuildingEditor panel(root);
    int published = 0;
    auto frame = [&] {
        ImGui::NewFrame();
        const auto dock = ImGui::DockSpaceOverViewport();
        ImGui::SetNextWindowDockID(dock, ImGuiCond_FirstUseEver);
        ImGui::Begin("Scene");
        ImGui::End();
        if (panel.draw(dock)) ++published;
        ImGui::Render();
    };
    frame();
    const std::string lot = "asset/objects/narusaka/NorthBlock0.object.json";
    panel.openAsset(lot);
    frame(); frame(); frame();
    auto* studio = ImGui::FindWindowByName("Building Studio");
    if (!studio || !panel.previewReady() || !studio->DockTabIsVisible || !studio->DockId ||
        studio->DockId != ImGui::FindWindowByName("Scene")->DockId)
        throw std::runtime_error("Building Studio did not open a docked model");
    auto child = [&](const char* name) -> ImGuiWindow* {
        for (auto* win : ImGui::GetCurrentContext()->Windows)
            if (win->RootWindow == studio && win->Active && std::string(win->Name).find(name)!=std::string::npos)
                return win;
        throw std::runtime_error(std::string("Missing panel ")+name);
    };
    auto activate = [&](ImGuiID id) { ImGui::ActivateItemByID(id); frame(); frame(); };
    for (const auto* label:{"建造与装修","北山宅地","南街宅地"})
    {
        activate(studio->GetID(label));
        if (!panel.previewReady() || !studio->DockTabIsVisible || ImGui::FindWindowByName("Room Studio"))
            throw std::runtime_error("Layout did not open inside Building Studio");
        child("Properties");
    }
    activate(studio->GetID("建筑外观"));
    auto* model = child("##model");
    auto signature = [&] {
        ImU32 hash = 0;
        for (const auto& v : model->DrawList->VtxBuffer)
            hash = ImHashData(&v,sizeof(v),hash);
        return hash;
    };
    const auto center = model->Rect().GetCenter();
    io.AddMousePosEvent(center.x,center.y);
    frame(); frame();
    const auto front = signature();
    io.AddMouseButtonEvent(0,true);
    frame();
    io.AddMousePosEvent(center.x+60,center.y+12);
    frame();
    io.AddMouseButtonEvent(0,false);
    frame(); frame();
    if (front==signature() || panel.dirty()) throw std::runtime_error("Rotation did not change just the view");
    auto floors = [&](const char* value) {
        activate(ImHashStr(value,0,child("##structure")->GetID("floors")));
    };
    floors("5");
    if (!panel.dirty() || !panel.previewReady()) throw std::runtime_error("Cannot preview five floors");
    activate(model->GetID("1F"));
    const auto ground = signature();
    activate(model->GetID("5F"));
    if (ground == signature()) throw std::runtime_error("Floor cut did not change");
    activate(model->GetID("全景"));
    panel.openAsset("asset/objects/narusaka/MarketStall0.object.json");
    if (!panel.dirty()) throw std::runtime_error("Asset switch lost a draft");
    activate(studio->GetID("撤销"));
    if (panel.dirty() || !panel.previewReady()) throw std::runtime_error("Undo did not restore the original building");
    activate(studio->GetID("重做"));
    panel.setSceneContext("asset/level/narusaka.level.json",true);
    activate(studio->GetID("###publish"));
    if (!panel.dirty() || published) throw std::runtime_error("Replaced modified level");
    panel.setSceneContext("asset/level/narusaka.level.json",false);
    activate(studio->GetID("###publish"));
    if (published!=1 || panel.dirty() || !panel.reloadPublishedScene()) throw std::runtime_error("Publish failed");
    for (auto base : {root/"asset",root/"runtime/asset"})
    {
        auto map = Narusaka::readAssetJson(base/"maps/narusaka.minimap.json");
        auto northFloors = [&](int x) {
            for (const auto& b : map["buildings"].array_items())
                if (b["front"][0].number_value()==x && b["front"][1].number_value()==4.25)
                    return b["floors"].int_value();
            return 0;
        };
        if (northFloors(-4)!=5 || northFloors(25)!=1 ||
            !fs::exists(base/"objects/narusaka/NorthBlock0.obj") || !fs::exists(base/"objects/narusaka/NorthBlock0.object.json"))
            throw std::runtime_error("Published to wrong lot");
    }
    panel.openAsset(lot);
    frame(); frame();
    floors("2");
    panel.requestClose();
    frame(); frame();
    if (!panel.visible() || !panel.dirty()) throw std::runtime_error("Close lost a draft");
    activate(studio->GetID("放弃更改并关闭"));
    if (panel.visible() || panel.dirty()) throw std::runtime_error("Discard failed");
    io.DisplaySize = {286,445};
    panel.openAsset("asset/objects/narusaka/KitayamaRuin.object.json");
    frame(); frame(); frame();
    if (!panel.previewReady() || child("##model")->Size.x>io.DisplaySize.x || studio->ScrollMax.y<=0)
        throw std::runtime_error("Narrow dock has no usable preview or vertical scrolling");
    panel.requestClose();
    frame();
    io.DisplaySize = {750,540};
    Narusaka::BuildingEditor environment(root, Narusaka::BuildingEditor::Kind::Environment);
    auto envFrame = [&] {
        ImGui::NewFrame();
        if (environment.draw(ImGui::DockSpaceOverViewport())) ++published;
        ImGui::Render();
    };
    environment.openAsset("asset/objects/narusaka/KitayamaCedar1.object.json");
    envFrame(); envFrame(); envFrame();
    studio = ImGui::FindWindowByName("Environment Studio");
    if (!studio || !studio->DockTabIsVisible || !environment.previewReady())
        throw std::runtime_error("Environment Studio failed to open a cedar");
    model = child("##model");
    const auto cedar = signature();
    ImGui::ActivateItemByID(ImHashStr("6",0,child("##structure")->GetID("layers")));
    envFrame(); envFrame(); envFrame();
    if (!environment.dirty() || !environment.previewReady() || signature()==cedar)
        throw std::runtime_error("Cedar layers did not change the preview");
    environment.setSceneContext("asset/level/kitayama_inner.level.json",false);
    ImGui::ActivateItemByID(studio->GetID("###publish"));
    envFrame(); envFrame();
    if (published!=2 || environment.dirty() || !environment.reloadPublishedScene() ||
        Narusaka::readAssetJson(root/"data/prefabs.json")["environment"]["KitayamaCedar1"]["layers"].int_value()!=6 ||
        !fs::exists(root/"runtime/asset/objects/narusaka/KitayamaCedar1.obj"))
        throw std::runtime_error("Cedar publish did not reach the inner forest");
    ImGui::DestroyContext();
    config.reset();
    fs::remove_all(root);
}
