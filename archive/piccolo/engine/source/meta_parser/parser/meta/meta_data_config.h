#pragma once

namespace NativeProperty
{
    const auto All = "All";

    const auto Fields = "Fields";
    const auto Methods = "Methods";

    const auto Enable  = "Enable";
    const auto Disable = "Disable";

    const auto WhiteListFields = "WhiteListFields";
    const auto WhiteListMethods = "WhiteListMethods";

    // Field descriptor keys. Values follow the key after '=' and keep their quotes
    // (Label="Volume") so downstream consumers can distinguish annotated from default.
    const auto Label     = "Label";
    const auto Category  = "Category";
    const auto Unit      = "Unit";
    const auto Widget    = "Widget";
    const auto AssetType = "AssetType";
    const auto Apply     = "Apply";
    const auto Options   = "Options";
    const auto Min       = "Min";
    const auto Max       = "Max";
    const auto Step      = "Step";
    const auto ReadOnly  = "ReadOnly";
    const auto Exclusive = "Exclusive";

} // namespace NativeProperty
