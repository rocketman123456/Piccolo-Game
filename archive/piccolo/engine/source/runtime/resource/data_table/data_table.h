#pragma once

#include "runtime/core/meta/json.h"

#include <string>
#include <vector>

namespace Piccolo
{
    // A document is a "schema" object mapping table names to field specs, plus one
    // object of entries per table. The same structure powers story life assets and
    // standalone *.table.json documents.
    void validateDataTable(const Json& root, std::vector<std::string>& errors);

    // Seed required fields from the schema. A reference stays unset if its target table is empty.
    Json defaultTableEntry(const Json& fields, const Json& root, const std::string& id);
} // namespace Piccolo
