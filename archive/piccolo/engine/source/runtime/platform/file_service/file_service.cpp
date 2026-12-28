#include "runtime/platform/file_service/file_service.h"

namespace Piccolo
{
    std::vector<std::filesystem::path> FileSystem::getFiles(const std::filesystem::path& directory)
    {
        namespace fs = std::filesystem;
        std::vector<fs::path> files;
        // Assets can disappear or become inaccessible while the editor is scanning.
        std::error_code error;
        fs::recursive_directory_iterator entry(directory, fs::directory_options::skip_permission_denied, error), end;
        for (; !error && entry != end; entry.increment(error))
        {
            std::error_code status_error;
            if (entry->is_regular_file(status_error))
                files.push_back(entry->path());
        }
        return files;
    }
} // namespace Piccolo
