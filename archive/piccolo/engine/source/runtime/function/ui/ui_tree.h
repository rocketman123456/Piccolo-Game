#pragma once
#include "ui_document.h"
#include <map>

namespace Piccolo::UI
{
    using Values = std::map<std::string, Json>;
    struct Insets
    {
        Vector2 start, end;
        Vector2 total() const { return start + end; }
    };
    float number(const Json& value, float fallback = 0);
    bool flag(const Json& value, bool fallback = true);
    UIColor color(const Json& value, UIColor fallback);
    struct Node
    {
        Json props, source, items, boundValue;
        UIStats* stats {};
        Values dependencies;
        Vector2 lastSpace, baseOffset;
        float lastUnit {}, lastFont {}, pitch {};
        int firstRow {}, lastRow {}, pageStart {}, pageEnd {}, columns {1};
        bool virtualized {}, invalid {true}, inherited {};
        std::string fallback, scope;
        bool literal {};
        int refresh(const Values& data,const std::filesystem::path& dir);
        bool updateWindow(const Values& data,const std::filesystem::path& dir);
        std::string rowId(int i) const;
        std::string id, type, text, action;
        std::filesystem::path font, image;
        std::vector<Node> children;
        int index {}, page {}, pages {1};
        bool enabled {}, pointerOnly {}, scroller {}, focusable {}, highlighted {};
        float highlightTime {};
        int highlightFrame {-1};
        Vector2 offset, extent, textSize, overflow;
        Insets padding, margin;
        float fontSize {}, wrap {}, scrollY {};
        UIRect box, clip;
        bool bind(const Json& source, const Values& data, const std::string& fallbackId,
                  const std::filesystem::path& dir, bool active = true, const std::string& prefix = {}, bool resolved = false);
        void measure(GameCanvas& canvas, Vector2 available, float unit);
        void place(Vector2 origin, UIRect bounds, std::vector<Node*>& order);
        bool reveal(const std::string& target, UIRect& area);
    };
}
