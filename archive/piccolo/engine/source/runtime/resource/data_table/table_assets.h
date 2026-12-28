#pragma once

#include "runtime/core/meta/json.h"
#include <string>
#include <vector>

namespace Piccolo
{
    // A schema field may derive one or more asset URLs from its scalar ID.
    void validateTableAssets(const Json& definition, std::vector<std::string>& errors);
}
