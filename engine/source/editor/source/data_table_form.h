#pragma once

#include "runtime/core/meta/json.h"

#include <string>

namespace Piccolo
{
    // Hosts own selection and search state. A new-ID buffer enables row management.
    bool drawDataTableForm(Json& draft, std::string& table, std::string& id, std::string& search,
                           std::string* newId = nullptr);
} // namespace Piccolo
