#include "editor/include/material_editor.h"
#include "editor/source/material_preview.h"
#include "editor/source/story_editor_document.h"
#include "runtime/core/log/log_system.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_type.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <imgui_internal.h>
#include <stdexcept>
#include <unordered_set>

using namespace Piccolo;
namespace fs = std::filesystem;
namespace
{
    void require(bool ok, const std::string& error) { if (!ok) throw std::runtime_error(error); }

    struct Project
    {
        fs::path cwd = fs::current_path();
        fs::path root = fs::temp_directory_path() / ("material-studio-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        Project()
        {
            fs::create_directories(root / "live/asset");
            fs::create_directories(root / "project/asset");
            fs::current_path(root);
            std::ofstream("settings.ini") << "BinaryRootFolder=live\nAssetFolder=asset\n";
            auto& ctx = g_runtime_global_context;
            ctx.m_logger_system = std::make_shared<LogSystem>();
            ctx.m_config_manager = std::make_shared<ConfigManager>();
            ctx.m_config_manager->initialize(root / "settings.ini");
            ctx.m_asset_manager = std::make_shared<AssetManager>();
        }
        ~Project()
        {
            g_runtime_global_context.shutdownSystems();
            fs::current_path(cwd);
            std::error_code ec; fs::remove_all(root, ec);
        }
    };

    // Uncompressed RGB TGA, two distinct columns: exercise UV sampling and true decoded pixels.
    void writeTexture()
    {
        const unsigned char bytes[] = {0,0,2,0,0,0,0,0,0,0,0,0,2,0,1,0,24,32, 0,0,255, 255,0,0};
        std::ofstream out("live/asset/stripe.tga", std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
    }

    void material()
    {
        Project project;
        auto& assets = *g_runtime_global_context.m_asset_manager;
        const std::string base = "asset/base.material.json", mid = "asset/metal.material.json", child = "asset/child.material.json";
        writeTexture();
        std::ofstream("live/" + base) << R"({"base_colour_texture_file":"asset/stripe.tga","roughness_factor":0.75})";
        std::ofstream("live/" + mid) << Json(Json::object{{"template", base}, {"overrides", Json::object{{"metallic_factor", .8}, {"roughness_factor", .17}}}}).dump();
        assets.refreshRegistry();
        const auto* record = assets.registry().find(mid);
        require(record != nullptr, "Material not indexed");
        const Json draft = Json::object{{"template", "asset://" + record->id}, {"overrides", Json::object{{"roughness_factor", .5}}}};
        std::string error;
        MaterialRes values;
        require(resolveMaterial(assets, child, &draft, values, error), error);
        require(values.m_roughness_factor == .5f && values.m_metallic_factor == .8f &&
                values.m_base_colour_texture_file == "asset/stripe.tga", "Nested inheritance lost a parent field or override precedence");
        MaterialSourceDesc first, second;
        first.m_factors = values;
        second = first; second.m_factors.m_roughness_factor = .17f;
        require(std::unordered_set<MaterialSourceDesc>{first, second}.size() == 2, "Distinct material factors alias the same GPU cache entry");
        const Json cycle = Json::object{{"template", mid}};
        require(!resolveMaterial(assets, base, &cycle, values, error) && values.m_roughness_factor == .5f, "Cycle replaced a valid result");
        const Json invalid = Json::object{{"template", base}, {"overrides", Json::object{{"roughness_factor", -1}}}};
        require(!resolveMaterial(assets, child, &invalid, values, error), "Negative roughness override accepted");
        const Json clearMap = Json::object{{"template", base}, {"overrides", Json::object{{"base_colour_texture_file", ""}}}};
        require(resolveMaterial(assets, child, &clearMap, values, error) && values.m_base_colour_texture_file.empty(), "Could not override an inherited map with an empty binding");
        require(resolveMaterial(assets, base, nullptr, values, error) && values.m_metallic_factor == 0, "Legacy untextured metallic channel no longer renders a dielectric");
        MaterialPreview preview;
        require(preview.render(assets, values, 0, error), error);
        constexpr int n = MaterialPreview::size;
        auto channel = [&](int x, int c) { return preview.pixels()[4*(n/2*n + x)+c]; };
        require(channel(n/3, 0) > channel(n/3, 2) && channel(2*n/3, 2) > channel(2*n/3, 0), "Preview did not map both TGA columns onto the sphere");
        const auto before = channel(n/3, 0);
        values.m_base_color_factor.x = .1f;
        require(preview.render(assets, values, 0, error) && channel(n/3, 0) < before, "Base factor did not modulate sampled texture");
        const Json wrong = Json::object{{"base_colour_texture_file", base}};
        require(!resolveMaterial(assets, child, &wrong, values, error) || !preview.render(assets, values, 0, error), "Non-image content was accepted by material validation");

        StoryDocument doc(StoryDocument::Kind::Material);
        Json opened;
        require(doc.load(child, opened, error) && opened.is_null(), "New asset loaded as an existing material");
        require(doc.publish(draft, error), error);
        require(assets.loadJson(child, opened) && opened == draft, "Published instance lost its sparse override structure");
        std::ofstream("live/" + child) << R"({"self_lit":true})";
        require(!doc.publish(clearMap, error) && assets.loadJson(child, opened) && opened["self_lit"].bool_value(), "Publish clobbered an externally modified deployed asset");
        require(doc.load(child, opened, error) && opened == draft, "Failed publish touched the source asset");
        std::ofstream("project/" + child) << R"({"unlit_blend":true})";
        require(!doc.publish(clearMap, error), "Publish clobbered an external source edit");

        ImGui::CreateContext();
        auto& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = {1280, 800};
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        io.Fonts->AddFontDefault();
        {
            const std::string fresh = "asset/fresh.material.json";
            auto editor = makeMaterialEditor();
            editor->openAsset(fresh);
            auto frame = [&] {
                ImGui::NewFrame();
                bool published = editor->draw(0);
                ImGui::Render();
                return published;
            };
            frame(); frame();
            auto* window = ImGui::FindWindowByName(editor->title());
            require(window != nullptr, "Material Studio did not open");
            auto press = [&](const char* button) { ImGui::ActivateItemByID(window->GetID(button)); return frame(); };
            press("New material");
            require(editor->dirty() && !fs::exists("live/" + fresh), "Creating a material wrote files before publishing");
            press("Undo");
            require(!editor->dirty(), "Undo did not return to the missing asset");
            press("Redo");
            require(editor->dirty(), "Redo did not restore the material draft");
            std::ofstream("live/" + fresh) << R"({"unlit_blend":true})";
            require(!press("Publish") && editor->dirty() && assets.loadJson(fresh, opened) && opened["unlit_blend"].bool_value(),
                    "External edit did not block publish and preserve the draft");
            press("Reload from disk"); frame(); press("Discard draft");
            require(!editor->dirty() && press("Publish") && assets.loadJson(fresh, opened) && opened["unlit_blend"].bool_value(),
                    "Reload kept a stale baseline after discarding the conflicting draft");
        }
        ImGui::DestroyContext();
    }
}

int main()
{
    try { material(); return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
