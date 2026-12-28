#include "runtime/resource/asset_manager/material_asset.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <algorithm>
#include <set>

namespace Piccolo
{
    // Material-specific layer on top of loadJson:
    //   1. shape check - reference syntax and *.material.json naming;
    //   2. template walk - fold the template chain into one flat object;
    //   3. decode - turn the folded fields into a MaterialRes;
    //   4. range/reference validation - clamps per MaterialRes constraints.
    // Every failure sets `error` and leaves `result` untouched.
    namespace
    {
        // A texture or template reference is either a stable "asset://<id>"
        // (never empty after the scheme) or a project-relative path that is
        // already lexically normal, rooted, and free of ".." traversal.
        bool reference(const std::string& url)
        {
            if (url.empty() || url.find('\0') != std::string::npos) return false;
            if (url.compare(0, 8, "asset://") == 0) return url.size() > 8;
            const std::filesystem::path path(url);
            return !path.has_root_path() && path.lexically_normal() == path && *path.begin() != "..";
        }

        // Step 2: fold a material document into `result`, topmost overrides
        // winning. Template recursion is depth-capped and cycle-checked by
        // `chain`; `draft` substitutes for the root document so editors can
        // validate unsaved buffers. Templates never see a draft - only the
        // root URL is loaded or substituted, and each cycle appends into the
        // same flat object, so a field wins by document depth (nearest
        // template last, root overrides first).
        bool fields(const AssetManager& assets, const std::string& url, const Json* draft,
                    std::set<std::filesystem::path>& chain, Json::object& result, std::string& error)
        {
            const auto fail = [&](const std::string& why) { error = url + ": " + why; return false; };
            if (!reference(url)) return fail("Invalid material reference");
            const auto file = assets.getFullPath(url).lexically_normal();
            if (file.extension() != ".json" || file.stem().extension() != ".material") return fail("Expected *.material.json");
            if (chain.size() >= 64 || !chain.insert(file).second) return fail("Cyclic or excessively deep material template chain");
            Json loaded;
            if (!draft && !assets.loadJson(url, loaded)) return fail("Cannot read material");
            const Json& doc = draft ? *draft : loaded;
            if (!doc.is_object()) return fail("Expected a material object");
            if (!doc.object_items().count("template"))
            {
                if (doc.object_items().count("overrides")) return fail("Overrides require a template");
                result = doc.object_items();
                return true;
            }
            if (!doc["template"].is_string() || doc["template"].string_value().empty()) return fail("Select a material template");
            if (doc.object_items().count("overrides") && !doc["overrides"].is_object()) return fail("Expected an overrides object");
            if (!fields(assets, doc["template"].string_value(), nullptr, chain, result, error)) return false;
            static const auto schema = Serializer::write(MaterialRes{});
            for (const auto& [key, value] : doc.object_items())
                if (schema.object_items().count(key)) return fail("Instance fields belong inside overrides: " + key);
            for (const auto& [key, value] : doc["overrides"].object_items())
            {
                if (!schema.object_items().count(key)) return fail("Unknown material override: " + key);
                result.insert_or_assign(key, value);
            }
            return true;
        }
    }

    // Entry point for the material layer. Steps 1-2 run via fields(); this
    // function owns steps 3-4 and the "result stays untouched on failure"
    // contract. `next` is fully decoded and validated before the final move.
    bool resolveMaterial(const AssetManager& assets, const std::string& url, const Json* draft,
                         MaterialRes& result, std::string& error)
    {
        std::set<std::filesystem::path> chain;
        Json::object values;
        error.clear();
        if (!fields(assets, url, draft, chain, values, error)) return false;
        MaterialRes next;
        // Legacy materials without an ORM texture are dielectrics. An explicit scalar
        // can now define a metal without requiring a 1x1 texture.
        // This must run before Serializer::read because defaults for a decoded
        // field arrive through Json here, not through MaterialRes's members.
        const auto mr = values.find("metallic_roughness_texture_file");
        if (!values.count("metallic_factor") && (mr == values.end() || mr->second.string_value().empty()))
            next.m_metallic_factor = 0;
        try { Serializer::read(Json(std::move(values)), next); }
        catch (const SerializationError& e) { error = url + ": " + e.what(); return false; }
        // Step 4: factors are validated after decode (Json numbers can exceed
        // member-type limits before assignment) and texture references after
        // template folding (a base template's texture may be overridden empty).
        const auto range = [&](float n, float max, const char* key) {
            if (n >= 0 && n <= max) return true;
            error = url + ": out of range: " + key;
            return false;
        };
        for (size_t i = 0; i < 4; ++i)
            if (!range(next.m_base_color_factor[i], 1, "base_color_factor")) return false;
        for (size_t i = 0; i < 3; ++i)
            if (!range(next.m_emissive_factor[i], 16, "emissive_factor")) return false;
        if (!range(next.m_metallic_factor, 1, "metallic_factor") || !range(next.m_roughness_factor, 1, "roughness_factor") ||
            !range(next.m_occlusion_strength, 1, "occlusion_strength") || !range(next.m_normal_scale, 4, "normal_scale")) return false;
        for (const auto& slot : materialMaps)
        {
            const auto& ref = next.*slot.file;
            if (ref.empty()) continue;
            if (!reference(ref)) { error = std::string(slot.key) + ": invalid texture reference"; return false; }
            const auto file = assets.getFullPath(ref);
            std::error_code ec;
            if (!std::filesystem::is_regular_file(file, ec)) { error = "Missing texture: " + ref; return false; }
        }
        result = std::move(next);
        return true;
    }
}
