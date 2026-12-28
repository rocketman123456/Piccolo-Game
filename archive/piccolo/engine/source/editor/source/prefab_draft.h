#pragma once

#include "runtime/core/meta/json.h"
#include <string>

namespace Piccolo::PrefabDraft
{
    const Json& component(const Json& definition, const std::string& type);
    Json set(const Json& definition, const std::string& type, const Json& entry);
    // Promote a whole override or a selected subset of its $edit fields. Never promote scene placement.
    Json promote(const Json& local, const Json& parent, const Json& entry);
}
