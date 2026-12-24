#include "editor/include/story_editor.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"
#include <chrono>
#include <fstream>
#include <imgui_internal.h>
#include <stdexcept>

using namespace Piccolo;
namespace fs = std::filesystem;

static void require(bool ok, const char* why)
{
    if (!ok) throw std::runtime_error(why);
}

int main()
{
    const auto root = fs::temp_directory_path() /
        ("story-studio-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const std::string url = "asset/scripts/test.json";
    fs::create_directories((root/url).parent_path());
    const auto cwd = fs::current_path();
    fs::current_path(root);
    const fs::path project = root/"project"/url;
    fs::create_directories(project.parent_path());
    std::ofstream(root/"test.ini") << "BinaryRootFolder=.\nAssetFolder=asset\n";
    std::ofstream(root/url) << R"({"states":{},"deployed":true})";
    std::ofstream(project) << R"({"initial":"intro","clock":{"start":"1996-04-06 16:50"},"residents":{"Nao":{"label":"奈绪"}},
        "states":{"intro":{"Nao":{"text":"你好","next":"end"}},"end":{"objective":"到达"}},
        "custom":{"name":"保留字段"}})";
    auto& context = g_runtime_global_context;
    context.m_config_manager = std::make_shared<ConfigManager>();
    context.m_config_manager->initialize(root/"test.ini");
    context.m_asset_manager = std::make_shared<AssetManager>();
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {1280,800};
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.Fonts->AddFontDefault();
    StoryEditor panel;
    auto frame = [&] {
        ImGui::NewFrame();
        panel.draw();
        ImGui::Render();
    };
    auto find = [](const char* part) -> ImGuiWindow* {
        for (auto* window : ImGui::GetCurrentContext()->Windows)
            if (window->Active && std::string(window->Name).find(part) != std::string::npos) return window;
        throw std::runtime_error(std::string("Missing panel: ")+part);
    };
    auto press = [&](ImGuiID id) {
        ImGui::ActivateItemByID(id);
        frame();
    };
    panel.open(url);
    frame();
    frame();
    auto* studio = ImGui::FindWindowByName("剧情工作台");
    require(studio && panel.focused() && !panel.modified(), "Editor did not open cleanly");
    auto* detail = find("剧情详情");
    auto objective = ImHashStr("当前目标",0,ImHashStr("intro",0,detail->ID));
    press(objective);
    io.AddInputCharactersUTF8("去唱片店");
    frame();
    require(panel.modified(), "Typing did not edit the state");
    ImGui::ClearActiveID();
    press(studio->GetID("撤销"));
    require(!panel.modified(), "Undo failed");
    press(studio->GetID("重做"));
    require(panel.modified(), "Redo failed");
    press(studio->GetID("试演草稿"));
    frame();
    auto* preview = find("/试演");
    press(ImHashStr("Nao",0,ImHashStr("Nao",0,preview->ID)));
    frame();
    press(preview->GetID("继续"));
    ImGui::NewFrame();
    ImGui::LogToBuffer();
    panel.draw();
    const std::string log = ImGui::GetCurrentContext()->LogBuffer.c_str();
    ImGui::LogFinish();
    ImGui::Render();
    require(log.find("到达") != std::string::npos, "Preview failed to follow dialogue");
    press(preview->GetID("结束试演"));
    frame();
    press(studio->GetID("角色日历"));
    frame();
    auto* calendar = find("/人物日程详情");
    auto* shifts = find("/时段导航");
    press(calendar->GetID("下周"));
    frame();
    press(calendar->GetID("1996-04-12"));
    frame();
    press(shifts->GetID("添加时段"));
    frame();
    auto* inspector = find("/时段详情");
    const int zero = 0;
    const auto row = ImHashData(&zero, sizeof(zero), inspector->ID);
    auto tab = [&](const char* name) { press(ImHashStr(name,0,row)); frame(); };
    auto edit = [&](int section, const char* label, const char* text) {
        const auto base = ImHashData(&section, sizeof(section), row);
        press(ImHashStr(label,0,base));
        io.AddInputCharactersUTF8(text);
        frame();
        ImGui::ClearActiveID();
    };
    tab("地点与行为");
    edit(1, "地点名称", "唱片店");
    tab("特殊剧情");
    const int event = 3;
    press(ImHashStr("交谈时触发特殊剧情",0,ImHashData(&event,sizeof(event),row)));
    frame();
    press(studio->GetID("保存并发布"));
    require(panel.modified(), "Published incomplete calendar event");
    press(studio->GetID("撤销"));
    frame();
    press(inspector->GetID("复制到当天"));
    frame();
    press(studio->GetID("撤销"));
    frame();
    press(studio->GetID("演出时间轴"));
    frame();
    auto* track = find("/演出详情");
    press(track->GetID("新演出 ID"));
    io.AddInputCharactersUTF8("arrival");
    frame();
    ImGui::ClearActiveID();
    press(track->GetID("添加演出"));
    frame();
    auto cue = [&](const char* label) { press(ImHashStr(label,0,ImHashStr("arrival",0,track->ID))); frame(); };
    cue("添加走位");
    cue("添加黑屏");
    cue("添加镜头");
    cue("添加动作");
    cue("添加对话");
    press(studio->GetID("保存并发布"));
    require(panel.modified(), "Published an empty dialogue");
    press(studio->GetID("撤销"));
    frame();
    Json saved;
    auto read = [&] { return context.m_asset_manager->loadJson(url,saved); };
    require(read() && saved["deployed"].bool_value(), "Rehearsal changed the live copy");
    press(studio->GetID("保存并发布"));
    require(!panel.modified() && read() && saved["states"]["intro"]["objective"].string_value()=="去唱片店" &&
            saved["custom"]["name"].string_value()=="保留字段", "Publish lost data");
    const auto& shiftsSaved = saved["residents"]["Nao"]["routine"].array_items();
    require(shiftsSaved.size()==1 && shiftsSaved.front()["behavior"]=="stay" &&
            shiftsSaved.front()["date"]=="1996-04-12" && shiftsSaved.front()["start"]=="16:50" &&
            shiftsSaved.front()["end"]=="17:50" && shiftsSaved.front()["place"]=="唱片店" &&
            shiftsSaved.front()["special"].is_null(), "Calendar lost date, time, place or undo");
    const auto& cues = saved["timelines"]["arrival"]["cues"].array_items();
    require(cues.size()==4 && cues[0]["actor"]=="$player" && cues[1]["type"]=="fade" &&
            cues[2]["type"]=="camera" && cues[3]["type"]=="action", "Timeline edits were not published in order");
    Json source;
    require(context.m_asset_manager->loadJson(project.string(),source) && source == saved,
            "Project and runtime disagree after publish");
    press(studio->GetID("撤销"));
    std::ofstream(root/url) << R"({"external":true})";
    press(studio->GetID("保存并发布"));
    require(panel.modified() && read() && saved["external"].bool_value(), "Overwrote an external edit");
    panel.open("asset/scripts/other.json");
    frame();
    require(ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopup) && panel.modified(), "Lost draft on switch");
    ImGui::DestroyContext();
    fs::current_path(cwd);
    fs::remove_all(root);
}
