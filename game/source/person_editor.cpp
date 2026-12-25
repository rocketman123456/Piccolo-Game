#include "person_editor.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"
#include <imgui.h>
#include <imgui_internal.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#ifdef _WIN32
#include <process.h>
#else
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif

namespace Narusaka
{
    namespace fs = std::filesystem;
    namespace
    {

        Json read(const fs::path& path)
        {
            std::ifstream input(path);
            std::string error;
            return Json::parse(std::string(std::istreambuf_iterator<char>(input), {}), error);
        }

        bool compile(const fs::path& project, const fs::path& job)
        {
#ifdef PICCOLO_PERSON_PYTHON
            const fs::path python = PICCOLO_PERSON_PYTHON;
#else
            const fs::path python = "python3";
#endif
            const auto script = project / "tools/character_asset.py";
#ifdef _WIN32
            return _wspawnlp(_P_WAIT, python.c_str(), python.c_str(), L"-B", script.c_str(), job.c_str(), nullptr) == 0;
#else
            std::string program = python.string(), tool = script.string(), folder = job.string(), flag = "-B";
            char* args[] = {program.data(), flag.data(), tool.data(), folder.data(), nullptr};
            pid_t pid;
            if (posix_spawnp(&pid, program.c_str(), nullptr, nullptr, args, environ) != 0)
                return false;
            int status;
            return waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
        }

    } // namespace

    bool PersonEditor::supports(const Piccolo::GObject& object) const
    {
        return object.tryGetComponentConst(Piccolo::AnimationComponent) != nullptr;
    }

    void PersonEditor::openAsset(const std::string& path)
    {
        m_visible = m_focus = true;
        if (dirty())
        {
            m_status="请先保存或重置当前人物，再切换资产。";
            return;
        }
        m_assets.clear();
        m_catalog = read(project / "data/people.json");
        std::error_code ec;
        fs::directory_iterator entry(project / "asset/people", ec), end;
        for (; !ec && entry != end; entry.increment(ec))
        {
            const auto& path = entry->path();
            if (path.extension() == ".json" && path.stem().extension() == ".person")
                m_assets.push_back(path.stem().stem().string());
        }
        std::sort(m_assets.begin(), m_assets.end());
        const auto& assets = Piccolo::g_runtime_global_context.m_asset_manager;
        const auto* record = assets ? assets->registry().resolve(path) : nullptr;
        auto name = fs::path(record ? record->path : path).stem().stem().string();
        if (!std::binary_search(m_assets.begin(), m_assets.end(), name))
            name = "Ritsu";
        load(name);
    }

    void PersonEditor::load(const std::string& name)
    {
        m_history = {};
        m_discard = false;
        m_status.clear();
        m_source = name;
        std::snprintf(m_name, sizeof(m_name), "%s", name.c_str());
        m_look = read(project / "asset/people" / (name + ".person.json")).object_items();
        m_motion_dirty = true;
        if (m_section>=m_catalog["panels"].array_items().size()) m_section=0;
        m_preview.focusHead(m_catalog["panels"][m_section]["head"].bool_value());
        preview();
    }

    Json PersonEditor::run(const char* action)
    {
        m_error.clear();
        const auto& config = *Piccolo::g_runtime_global_context.m_config_manager;
        const auto& runtime = config.getAssetFolder();
        const Json request = Json::object {{"action",action},{"look",m_look},{"source",m_source},
                                          {"name",m_name},{"runtime",runtime.generic_string()},{"motion",m_motion_dirty}};
        std::error_code ec;
        auto job = fs::temp_directory_path(ec) /
                   ("piccolo-person-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        if (ec || !fs::create_directory(job, ec))
        {
            m_error = "无法创建临时目录";
            return {};
        }
        Json result;
        if (Piccolo::AssetManager::writeJson(job / "request.json", request.dump()) && compile(project,job))
            result = read(job / "result.json");
        fs::remove_all(job,ec);
        m_error = result.is_object() ? result["error"].string_value() : "无法生成人物，请检查 Python 3 和项目工具路径。";
        return result;
    }

    void PersonEditor::preview()
    {
        m_pending = false;
        m_preview.clear();
        const auto result = run("preview");
        if (!m_error.empty()) return;
        try
        {
            if (!m_preview.load(result))
            {
                m_error = "人物模型或动作数据无效";
                return;
            }
            if (m_motion_dirty)
                m_colors = result["colors"];
            m_motion_dirty = false;
        }
        catch (const Piccolo::SerializationError& error)
        {
            m_error = error.what();
        }
    }

    void PersonEditor::focusDraft()
    {
        m_visible = m_focus = m_discard = true;
        m_status="人物有未保存的修改，请先保存或放弃更改。";
    }

    bool PersonEditor::draw(unsigned int dock)
    {
        m_focused = false;
        if (!m_visible || !dock)
            return false;
        ImGui::SetNextWindowDockID(dock, ImGuiCond_FirstUseEver);
        if (m_focus)
        {
            ImGui::SetNextWindowFocus();
            m_focus = false;
        }
        const bool shown = ImGui::Begin(title(), &m_visible,
                                        dirty() ? ImGuiWindowFlags_UnsavedDocument : 0);
        m_focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        m_visible = keepOpen(m_visible);
        if (!m_visible && dirty())
            focusDraft();
        if (!shown)
        {
            ImGui::End();
            return false;
        }
        drawHeader();
        ImGui::Separator();
        const auto area = ImGui::GetContentRegionAvail();
        const bool narrow = area.x < 510.f;
        const float height = std::max(245.f, area.y - 2 * ImGui::GetFrameHeightWithSpacing() - 10);
        if (ImGui::BeginChild("##model", {narrow ? 0.f : area.x * .44f, narrow ? 300.f : height},
                              0, ImGuiWindowFlags_NoScrollbar))
            m_preview.draw(m_name, m_look["height"].int_value());
        ImGui::EndChild();
        if (!narrow) ImGui::SameLine();
        if (ImGui::BeginChild("##look", {0, narrow ? 380.f : height}))
            drawFields();
        ImGui::EndChild();
        // A slider gesture changes the document continuously, but the compiler runs on release only.
        if (m_pending && !ImGui::IsAnyItemActive()) preview();
        ImGui::Separator();
        const bool published = drawFooter();
        ImGui::End();
        return published;
    }

    void PersonEditor::drawHeader()
    {
        const float width = ImGui::GetContentRegionAvail().x;
        const bool narrow = width < 465.f;
        const bool one_row = width >= 555.f;
        const float field = narrow ? std::max(70.f, width - 134.f) :
                                     std::min(170.f, (width - (one_row ? 325.f : 226.f)) * .5f);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("人物资产");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(field);
        ImGui::BeginDisabled(dirty());
        if (ImGui::BeginCombo("##person",m_source.c_str()))
        {
            for (const auto& name : m_assets)
                if (ImGui::Selectable(name.c_str(),name==m_source))
                    load(name);
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        if (!narrow) ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("另存名称");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(field);
        m_history.finishUnless(ImGui::GetActiveID());
        char name[sizeof(m_name)];
        std::snprintf(name, sizeof(name), "%s", m_name);
        if (ImGui::InputText("##name",name,sizeof(name),ImGuiInputTextFlags_CharsNoBlank))
        {
            change("", name, ImGui::GetItemID());
        }
        ImGui::SameLine();
        if (ImGui::Button("重置"))
            load(m_source);
        const auto& io = ImGui::GetIO();
        const bool key = m_focused && !io.WantTextInput && !io.KeyAlt && (io.KeyCtrl || io.KeySuper) &&
                         ImGui::IsKeyPressed(ImGuiKey_Z, false);
        for (bool redo : {false, true})
        {
            if (redo || one_row)
                ImGui::SameLine();
            ImGui::BeginDisabled(!m_history.next(redo));
            if (ImGui::Button(redo ? "重做" : "撤销") || (key && redo == io.KeyShift))
                m_history.step(redo, [&](const Edit& edit) {
                    apply(edit.key, redo ? edit.after : edit.before);
                    return true;
                });
            ImGui::EndDisabled();
        }
    }

    bool PersonEditor::drawFooter()
    {
        bool published = false;
        ImGui::PushTextWrapPos(0);
        if (m_pending)
            ImGui::TextDisabled("松开滑块后更新预览");
        else if (!m_error.empty())
            ImGui::TextColored({1,.57f,.41f,1},"%s",m_error.c_str());
        else if (!m_status.empty())
            ImGui::TextColored({.43f,.92f,.79f,1},"%s",m_status.c_str());
        else
            ImGui::TextDisabled("%s", m_source == m_name ? "更新所有共用场景。修改名称可另存人物。" :
                                                          "英文开头，可含数字和下划线，不覆盖已有资产。");
        ImGui::PopTextWrapPos();
        ImGui::BeginDisabled(!dirty() || !m_name[0] || !m_preview.ready() || m_pending);
        if (ImGui::Button(m_source==m_name ? "保存并发布###publish" : "另存并发布###publish",{134,0}) && run("save")["saved"].bool_value())
        {
            if (m_source!=m_name)
            {
                m_history = {}; // Save As establishes a new document identity.
                m_assets.emplace_back(m_name);
                std::sort(m_assets.begin(),m_assets.end());
            }
            m_source=m_name;
            m_status="已发布  /  "+m_source+".person.json   +   "+m_source+".object.json";
            published=true;
            m_history.markSaved();
            m_discard=false;
        }
        ImGui::EndDisabled();
        if (m_discard)
        {
            if (ImGui::GetContentRegionAvail().x > 410.f) ImGui::SameLine();
            if (ImGui::Button("放弃更改并关闭"))
            {
                m_history = {};
                m_visible = false;
            }
            ImGui::SameLine();
            if (ImGui::Button("继续编辑")) m_discard=false;
        }
        return published;
    }
} // namespace Narusaka
