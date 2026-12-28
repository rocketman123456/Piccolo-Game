#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/function/global/global_context.h"
#include "runtime/platform/file_service/file_service.h"
#include "runtime/resource/config_manager/config_manager.h"

#include <array>
#include <algorithm>

namespace Piccolo
{
    namespace fs = std::filesystem;
    namespace
    {
        // One root (deployed or authoring) participating in the move. `linked`
        // and `removed` record how far the filesystem phase got, which is what
        // rollback() needs to undo precisely.
        struct Location { fs::path oldFile, newFile; bool linked {}, removed {}; };
        // A move target must be a canonical, project-relative, normalized name:
        // no backslash, no colon (absolute or drive-style), no NUL, no "..",
        // and not empty/".", all checked against the lexically normalized
        // form so "a/./b" is rejected rather than silently normalized.
        bool localName(const std::string& value)
        {
            fs::path p(value);
            return !value.empty() && value.find_first_of("\\:") == value.npos && value.find('\0') == value.npos &&
                   value == p.lexically_normal().generic_string() && !p.has_root_path() &&
                   *p.begin() != ".." && !p.filename().empty() && p.filename() != ".";
        }
        // Symlink-safe containment: canonicalize both sides, then require a
        // non-empty relative path that does not escape via "..".
        bool below(const fs::path& folder, const fs::path& path)
        {
            std::error_code ec;
            const auto child = fs::canonical(path, ec);
            if (ec) return false;
            const auto base = fs::canonical(folder, ec);
            const auto relative = child.lexically_relative(base);
            return !ec && !relative.empty() && *relative.begin() != "..";
        }
        bool absent(const fs::path& path)
        {
            std::error_code ec;
            return fs::symlink_status(path, ec).type() == fs::file_type::not_found;
        }
        // Full byte comparison (not size/mtime): the deployed and authoring
        // copies must be identical before one move may claim to move both.
        bool sameBytes(const fs::path& a, const fs::path& b)
        {
            std::ifstream left(a, std::ios::binary), right(b, std::ios::binary);
            std::array<char, 32768> x, y;
            while (left && right)
            {
                left.read(x.data(), x.size()); right.read(y.data(), y.size());
                if (left.gcount() != right.gcount() || !std::equal(x.begin(), x.begin() + left.gcount(), y.begin())) return false;
            }
            return left.eof() && right.eof() && !left.bad() && !right.bad();
        }
        bool configured(const fs::path& root, const std::string& url, std::string& error)
        {
            // Source configurations live in configs/{development,deployment}; published ones are next to the executable.
            for (const auto& folder : {root, root / "configs/development", root / "configs/deployment"})
            {
                std::error_code ec;
                if (absent(folder)) continue;
                for (fs::directory_iterator i(folder, ec), end; !ec && i != end; i.increment(ec))
                {
                    if (i->path().extension() != ".ini") continue;
                    std::ifstream input(i->path());
                    if (!input) { error = "Cannot inspect configuration: " + i->path().string(); return true; }
                    std::string line;
                    while (std::getline(input, line))
                    {
                        if (!line.empty() && line.back() == '\r') line.pop_back();
                        const auto pos = line.find('=');
                        if (pos != line.npos && fs::path(line.substr(pos + 1)).lexically_normal().generic_string() == url)
                        { error = "Path is referenced by configuration: " + i->path().string(); return true; }
                    }
                    if (input.bad()) { error = "Cannot read configuration: " + i->path().string(); return true; }
                }
                if (ec) { error = ec.message(); return true; }
            }
            return false;
        }
    }

    // A move is a checked, ordered transaction. Order matters at every step:
    //   1. static shape checks (naming, extension, type, project containment);
    //   2. per-root checks (source exists as a regular file, destination and
    //      its ".saving" sibling are absent, no configuration names the path);
    //   3. identity agreement (bytes, registry records, expected id and
    //      fingerprint must all match, or the user is acting on stale data);
    //   4. reserve destinations with no-replace hard links, then remove the
    //      sources, updating both registry indexes;
    //   5. on any failure past reservation, roll the filesystem back before
    //      restoring the index entries.
    // Checks run to completion before any filesystem mutation, so a rejected
    // move leaves the tree exactly as it was.
    bool AssetManager::moveAsset(const std::string& from, const std::string& to, std::string& error,
                                 const fs::path& authoringRoot, const std::string& expectedId,
                                 const std::string& expectedFingerprint)
    {
        error.clear();
        const auto fail = [&](std::string message) { error = std::move(message); return false; };
        if (!localName(from) || !localName(to) || from == to || fs::path(to).extension() == ".saving" ||
            AssetRegistry::fileType(from) != AssetRegistry::fileType(to))
            return fail("Choose a different relative path with the same asset type and extension.");
        if (fs::path(from).extension() != fs::path(to).extension()) return fail("Keep the asset's file extension.");
        // Use stable local copies: refresh invalidates references into the index.
        const std::string oldPath = from, newPath = to, id = expectedId, fingerprint = expectedFingerprint;
        const auto& config = *g_runtime_global_context.m_config_manager;
        const fs::path root = config.getRootFolder(), assets = config.getAssetFolder();
        auto subfolder = assets.lexically_normal().lexically_relative(root.lexically_normal());
        if (subfolder.empty() || *subfolder.begin() == "..") return fail("Assets must be within the project.");
        std::error_code ec;
        const bool separate = !authoringRoot.empty() && !fs::equivalent(root, authoringRoot, ec);
        if (ec) return fail("Cannot locate the authoring project: " + ec.message());
        std::vector<Location> files {{root / oldPath, root / newPath}};
        if (separate) files.push_back({authoringRoot / oldPath, authoringRoot / newPath});
        for (size_t i = 0; i < files.size(); ++i)
        {
            const auto& loc = files[i];
            const auto base = i ? authoringRoot / subfolder : assets;
            if (!below(base, loc.oldFile.parent_path()) || !below(base, loc.newFile.parent_path()) ||
                !fs::is_regular_file(fs::symlink_status(loc.oldFile, ec)) || ec)
                return fail("Source must be a project-owned regular file and both folders must exist: " + loc.oldFile.string());
            if (!absent(loc.newFile) || !absent(loc.newFile.string() + ".saving") || !absent(loc.oldFile.string() + ".saving"))
                return fail("Destination already exists or a file is being saved: " + loc.newFile.string());
            if (configured(i ? authoringRoot : root, oldPath, error)) return false;
        }
        if (separate && !sameBytes(files[0].oldFile, files[1].oldFile))
            return fail("Project and deployed files differ. Reconcile external changes before moving.");

        refreshRegistry();
        AssetRegistry source;
        auto scanSource = [&] { source.refresh(authoringRoot, authoringRoot / subfolder, FileSystem{}.getFiles(authoringRoot / subfolder)); };
        if (separate) scanSource();
        if (fs::path(oldPath).parent_path() != fs::path(newPath).parent_path() && fs::path(oldPath).extension() == ".json" &&
            AssetRegistry::fileType(oldPath) != "mesh_bind" && AssetRegistry::fileType(oldPath) != "mesh")
        {
            Json doc;
            if (!loadJson(oldPath, doc)) return fail("Cannot inspect relative references in the source JSON.");
            if (!doc["sections"].object_items().empty()) return fail("Moving this story to a different folder would break its relative section references.");
        }
        const auto* original = m_registry.find(oldPath);
        if (!original || (!id.empty() && original->id != id) || (!fingerprint.empty() && original->fingerprint != fingerprint))
            return fail("The selected asset changed since the move was opened. Select it again.");
        for (auto* index : {&m_registry, separate ? &source : nullptr})
        {
            if (!index) continue;
            const auto* record = index->find(oldPath);
            if (!record || record->id != original->id || record->fingerprint != original->fingerprint || record->fingerprint.empty())
                return fail("Project and deployment do not agree on the asset identity or contents.");
            if (!index->storageError().empty()) return fail(index->storageError());
            if (!absent(index->m_manifest.string() + ".saving")) return fail("An identity catalog is being saved.");
            if (index->m_catalog.count(newPath)) return fail("Destination is reserved by another asset identity.");
            if (const auto* owner = index->pathUser(oldPath)) return fail("Legacy path is still used by " + *owner + ". Update that reference to an asset ID first.");
            if (!index->users(newPath).empty()) return fail("Destination is already referenced as a missing asset.");
        }
        // Reserve every destination without replacing anything, even if another process raced the checks.
        // A hard link and unlink provide no-replace semantics on all supported hosts and keep all bytes/metadata.
        const auto rollback = [&] {
            for (auto& loc : files)
            {
                if (!loc.linked) continue;
                std::error_code e;
                if (loc.removed) fs::create_hard_link(loc.newFile, loc.oldFile, e);
                if (!e && fs::equivalent(loc.oldFile, loc.newFile, e) && !e) fs::remove(loc.newFile, e);
                if (e) error += " Recovery copy retained at " + loc.newFile.string() + ": " + e.message();
            }
        };
        for (auto& loc : files)
        {
            fs::create_hard_link(loc.oldFile, loc.newFile, ec);
            if (ec) { error = "Cannot reserve destination (existing file or unsupported filesystem): " + ec.message(); rollback(); return false; }
            loc.linked = true;
        }
        for (auto& loc : files)
        {
            if (!fs::equivalent(loc.oldFile, loc.newFile, ec) || ec || !fs::remove(loc.oldFile, ec))
            { error = "Source changed or could not be removed: " + loc.oldFile.string(); rollback(); return false; }
            loc.removed = true;
        }
        m_registry.moved(oldPath, newPath);
        if (separate) source.moved(oldPath, newPath);
        refreshRegistry();
        if (separate) scanSource();
        if (!m_registry.storageError().empty() || (separate && !source.storageError().empty()))
        {
            error = !m_registry.storageError().empty() ? m_registry.storageError() : source.storageError();
            rollback();
            m_registry.moved(newPath, oldPath); refreshRegistry();
            if (separate) { source.moved(newPath, oldPath); scanSource(); }
            return false;
        }
        return true;
    }
}
