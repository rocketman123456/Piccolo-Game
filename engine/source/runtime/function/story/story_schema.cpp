#include "runtime/function/story/story_asset.h"
#include "runtime/resource/data_table/data_table.h"

namespace Piccolo
{
    // Story validation reuses the shared table checker unchanged.
    void validateStorySchema(const Json& root, std::vector<std::string>& errors)
    {
        validateDataTable(root, errors);
    }
} // namespace Piccolo
