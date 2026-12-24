#pragma once

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "json11.hpp"

using AstNode = json11::Json;

namespace fs = std::filesystem;

#include "meta/meta_data_config.h"
#include "meta/meta_utils.h"

#include "mustache.hpp"

namespace Mustache = kainjow::mustache;
