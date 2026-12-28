#include "editor/include/data_table_editor.h"
#include "editor/include/story_editor.h"
#include "editor/include/editor_registry.h"
#include "editor/source/story_editor_document.h"
#include "runtime/function/story/story_asset.h"
#include "runtime/function/story/story.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"
#include "runtime/resource/data_table/data_table.h"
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
        "schema":{"notes":{"label":"备注","fields":[{"key":"visible","label":"可见","type":"bool"}]}},
        "notes":{"first":{"visible":false}},"custom":{"name":"保留字段"}})";
    auto& context = g_runtime_global_context;
    context.m_config_manager = std::make_shared<ConfigManager>();
    context.m_config_manager->initialize(root/"test.ini");
    context.m_asset_manager = std::make_shared<AssetManager>();
    {
        const std::string book="asset/scripts/split.json";
        const auto source = project.parent_path();
        std::ofstream(source/"split.json") << R"({"initial":"intro","sections":{"states":"chapter.json","locations":"places.json"}})";
        std::ofstream(source/"chapter.json") << R"({"intro":{"objective":"old"}})";
        std::ofstream(source/"places.json") << R"({"hill":{"label":"山上","position":[0,0,3]}})";
        StoryDocument document;
        Json draft, live;
        std::string error;
        require(document.load(book,draft,error) && draft["states"]["intro"]["objective"]=="old", "Missing chapter");
        auto edited=draft.object_items();
        edited["states"]=Json::object {{"intro",Json::object {{"objective","new"}}}};
        require(document.publish(edited,error) && loadStoryAsset(book,live,error) && live==Json(edited),"Split publish lost data");
        Json index;
        require(context.m_asset_manager->loadJson(book,index) && index["states"].is_null() &&
                index["sections"]["states"]=="chapter.json","Publish flattened story files");
        std::ofstream(source/"places.json") << "{}";
        require(!document.publish(draft,error) && loadStoryAsset(book,live,error) && live==Json(edited),"Concurrent edit partially published");
        std::ofstream(source/"split.json") << R"({"sections":{"states":"../chapter.json"}})";
        require(!document.load(book,draft,error),"Allowed imports outside the story directory");
        std::ofstream(source/"split.json") << R"({"states":{},"sections":{"states":"chapter.json"}})";
        require(!document.load(book,draft,error),"Silent conflict between inline and imported states");
        edited["locations"]=Json::object {{"street",Json::object {{"label","街"},{"position",Json::array{0,0,0}},
            {"links",Json::array{"missing"}}}}};
        require(!StoryRuntime::validate(edited).empty(),"Missing destination passed validation");
        edited.erase("locations");
        edited["schema"]=Json::object {{"states",Json::object {{"label","剧情"},{"fields",Json::array{
            Json::object {{"key","priority"},{"label","优先级"},{"type","integer"},{"required",true}}}}}}};
        require(!StoryRuntime::validate(edited).empty(),"Missing required schema field passed validation");
    }
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {1280,800};
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.Fonts->AddFontDefault();
    {
        const std::string tableUrl = "asset/tables/test.table.json";
        const auto source = root / "project" / tableUrl;
        fs::create_directories(source.parent_path());
        fs::create_directories((root / tableUrl).parent_path());
        std::ofstream(source) << R"({"schema":{"goods":{"label":"商品","fields":[
            {"key":"label","label":"名称","type":"text","required":true},
            {"key":"cost","label":"售价","type":"integer","min":0.5,"max":8,"required":true},
            {"key":"shop","label":"商店","type":"ref","table":"shops","required":true}]}},
            "shops":{"street":"街角店"},"goods":{"disc":{"label":"唱片","shop":"street","cost":3,"custom":7}},
            "sections":"opaque metadata","revision":1})";
        std::ofstream(root/tableUrl) << R"({"deployed":true})";
        EditorRegistry registry;
        bool visible = false;
        registry.panels.push_back({"Inspector", &visible, false});
        std::string settingsError;
        const auto settings = Json::parse(R"({"commands":{"focus":{"label":"聚焦","shortcut":"F6"}},
            "panels":{"Inspector":true}})", settingsError);
        require(registry.configure(settings, settingsError) && visible && registry[EditorRegistry::Focus].label == "聚焦",
                "Panel and command configuration was not applied");
        const auto conflict = Json::parse(R"({"commands":{"focus":{"shortcut":"F5"}},"panels":{"Inspector":false}})",settingsError);
        require(!registry.configure(conflict, settingsError) && !settingsError.empty() && visible,
                "Shortcut conflict partially applied the panel configuration");
        io.AddKeyEvent(ImGuiKey_F6, true);
        ImGui::NewFrame();
        require(registry.pressed(EditorRegistry::Focus) && !registry.pressed(EditorRegistry::Play),
                "Configured shortcut did not activate its command");
        ImGui::Render();
        io.AddKeyEvent(ImGuiKey_F6, false);
        require(registry.add(makeDataTableEditor()) && !registry.add(makeDataTableEditor()),
                "Duplicate editor replaced the registered tool");
        auto* tool = registry.find("table");
        require(tool && !registry.find("unknown"), "Asset type selected the wrong editor");
        auto frame = [&] {
            ImGui::NewFrame();
            const bool published = tool->draw(0);
            ImGui::Render();
            return published;
        };
        auto press = [&](ImGuiID widget) { ImGui::ActivateItemByID(widget); return frame(); };
        tool->openAsset(tableUrl);
        frame(); frame();
        auto* window = ImGui::FindWindowByName(tool->title());
        require(window && !tool->dirty(), "Could not open standalone table");
        const auto group = ImHashStr("goods", 0, window->ID);
        const auto selector = ImHashStr("资源 ID", 0, ImHashStr("资源 ID", 0, group));
        press(selector);
        frame();
        const auto& popups = ImGui::GetCurrentContext()->OpenPopupStack;
        require(!popups.empty() && popups.back().Window, "Entry search did not open");
        press(popups.back().Window->GetID("搜索"));
        io.AddInputCharactersUTF8("not-a-match");
        frame();
        ImGui::NewFrame();
        ImGui::LogToBuffer();
        tool->draw(0);
        const std::string results = ImGui::GetCurrentContext()->LogBuffer.c_str();
        ImGui::LogFinish();
        ImGui::Render();
        require(results.find("没有匹配的条目") != std::string::npos && !tool->dirty(), "Search did not filter rows");
        ImGui::ClosePopupsExceptModals();
        frame();
        press(ImHashStr("新条目 ID", 0, group));
        io.AddInputCharactersUTF8("tape");
        frame(); ImGui::ClearActiveID();
        press(ImHashStr("新增", 0, group));
        require(registry.dirty() == tool && registry.focused(), "Dirty or focused tool missing from command routing");
        tool->openAsset(tableUrl);
        require(tool->dirty(), "Reopening a table discarded its draft");
        frame();
        press(window->GetID("撤销"));
        require(!tool->dirty(), "Table undo did not remove the new row");
        press(window->GetID("重做"));
        require(tool->dirty(), "Table redo lost the new row");
        require(press(window->GetID("保存并发布")) && !tool->dirty(), "Table publish did not commit");
        Json live, author;
        require(context.m_asset_manager->loadJson(tableUrl, live) &&
                context.m_asset_manager->loadJson(source.string(), author) && live == author &&
                live["goods"]["disc"]["custom"] == 7 && live["goods"]["tape"]["cost"] == 1 &&
                live["goods"]["tape"]["shop"] == "street" && live["sections"] == "opaque metadata",
                "Table publish lost unknown data, row defaults or a document copy");
        press(ImHashStr("删除条目", 0, group));
        std::ofstream(root/tableUrl) << R"({"external":true})";
        require(!press(window->GetID("保存并发布")) && tool->dirty() &&
                context.m_asset_manager->loadJson(tableUrl, live) && live["external"].bool_value(),
                "Publishing a table overwrote an external change");
        press(window->GetID("撤销"));
        require(!tool->dirty(), "Deleting a table row was not undoable");
        auto tables = author.object_items();
        tables["shops"] = Json::object {};
        std::vector<std::string> issues;
        validateDataTable(tables, issues);
        require(!issues.empty() && issues.front().find("goods/disc.shop") != std::string::npos,
                "Missing cross-table reference lacked its row and field");
        std::ofstream(source) << Json(tables).dump();
        tool->openAsset(tableUrl);
        frame();
        require(!press(window->GetID("保存并发布")) && context.m_asset_manager->loadJson(tableUrl, live) &&
                live["external"].bool_value(), "Invalid table reached the runtime copy");
        const std::string fresh = "asset/tables/fresh.table.json";
        tool->openAsset(fresh);
        frame();
        require(!fs::exists(root/fresh), "Opening a missing table wrote a file");
        press(window->GetID("新建数据表"));
        require(tool->dirty() && press(window->GetID("保存并发布")) &&
                context.m_asset_manager->loadJson(fresh, live) && live["entries"].is_object() &&
                live["schema"]["entries"]["fields"].is_array(), "Explicit table creation failed");
    }
    StoryEditor panel;
    EditorRegistry windows;
    bool inspectorVisible = true;
    windows.panels.push_back({"Inspector", &inspectorVisible, true});
    windows.add(makeDataTableEditor());
    auto* table = windows.find("table");
    table->openAsset("asset/tables/fresh.table.json");
    windows.registerWindowSettings(panel);
    using Workspace = StoryEditor::Workspace;
    panel.open(url, Workspace::Resources);
    inspectorVisible = false;
    const std::string layout = ImGui::SaveIniSettingsToMemory();
    table->requestClose();
    panel.requestClose(Workspace::Resources);
    ImGui::NewFrame();
    panel.draw();
    table->draw(0);
    ImGui::Render();
    require(!panel.visible(Workspace::Resources) && !table->visible(), "Menu did not close resource windows");
    inspectorVisible = true;
    ImGui::LoadIniSettingsFromMemory(layout.c_str());
    windows.restoreWindows(url);
    require(!inspectorVisible && table->visible() && panel.visible(Workspace::Resources) && !panel.visible(Workspace::Story),
            "Restoring layout lost hidden panels or opened the wrong story workspace");
    panel.requestClose(Workspace::Resources);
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
    auto* studio = ImGui::FindWindowByName("Story Studio");
    require(studio && panel.focused() && !panel.modified(), "Editor did not open cleanly");
    press(find("/创作首页")->GetID("编辑开场"));
    frame();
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
    press(ImHashStr("奈绪",0,ImHashStr("Nao",0,preview->ID)));
    frame();
    press(preview->GetID("编辑这句台词"));
    frame();
    find("/剧情详情");
    press(studio->GetID("试演草稿"));
    frame();
    press(ImHashStr("奈绪",0,ImHashStr("Nao",0,preview->ID)));
    frame();
    press(preview->GetID("继续"));
    ImGui::NewFrame();
    ImGui::LogToBuffer();
    panel.draw();
    const std::string log = ImGui::GetCurrentContext()->LogBuffer.c_str();
    ImGui::LogFinish();
    ImGui::Render();
    require(log.find("到达") != std::string::npos, "Preview failed to follow dialogue");
    panel.open(url, StoryEditor::Workspace::Resources);
    frame();
    find("/生活详情");
    find("/试演");
    panel.open(url);
    frame();
    press(preview->GetID("结束试演"));
    frame();
    const bool hadEdits = panel.modified();
    panel.open(url, StoryEditor::Workspace::Resources);
    frame();
    auto* resources = find("Story Resources");
    for (const auto& [label, target] : {std::pair {"Routines", "/生活详情"}, {"References", "/引用详情"},
                                        {"Data & UI", "/数据详情"}})
    {
        press(resources->GetID(label));
        frame();
        find(target);
        require(panel.modified()==hadEdits, "Navigation changed the current draft");
        if (std::string(target) == "/数据详情")
        {
            const auto row = ImHashStr("first", 0, ImHashStr("notes", 0, find(target)->ID));
            press(ImHashStr("可见", 0, ImHashStr("visible", 0, row)));
            frame();
        }
    }
    panel.open(url);
    frame();
    find("/数据详情");
    find("/剧情详情");
    press(studio->GetID("Calendar"));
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
    tab("Activities");
    edit(1, "地点名称", "唱片店");
    tab("Events");
    const int event = 3;
    press(ImHashStr("交谈时触发特殊剧情",0,ImHashData(&event,sizeof(event),row)));
    frame();
    press(studio->GetID("保存并发布"));
    require(panel.modified(), "Published incomplete calendar event");
    press(studio->GetID("Home"));
    frame();
    auto* issues = find("/错误列表");
    press(ImHashStr("定位", 0, ImHashData(&zero, sizeof(zero), issues->ID)));
    frame();
    inspector = find("/时段详情");
    press(studio->GetID("撤销"));
    frame();
    press(inspector->GetID("复制到当天"));
    frame();
    press(studio->GetID("撤销"));
    frame();
    panel.open(url, StoryEditor::Workspace::Resources);
    frame();
    press(resources->GetID("Timeline"));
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
    press(resources->GetID("保存并发布"));
    require(panel.modified(), "Published an empty dialogue");
    press(resources->GetID("撤销"));
    panel.open(url);
    frame();
    Json saved;
    auto read = [&] { return context.m_asset_manager->loadJson(url,saved); };
    require(read() && saved["deployed"].bool_value(), "Rehearsal changed the live copy");
    press(studio->GetID("保存并发布"));
    require(!panel.modified() && read() && saved["states"]["intro"]["objective"].string_value()=="去唱片店" &&
            saved["custom"]["name"].string_value()=="保留字段" && saved["notes"]["first"]["visible"].bool_value(),
            "Publish lost data or an embedded table edit");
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
