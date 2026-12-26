#pragma once
#include "ui_tree.h"
#include <deque>

namespace Piccolo::UI
{
    class TextEditor
    {
    public:
        void reset() { *this = TextEditor{}; }
        bool edit(Node& field, GameCanvas& canvas, float unit, bool clicked, bool dragging);
        void paint(const Node& field, GameCanvas& canvas, Vector2 pos, UIColor ink, float unit, bool focused);
    private:
        struct Snapshot { std::string text; size_t cursor, anchor; };
        std::deque<Snapshot> undo, redo;
        size_t cursor {}, anchor {};
        Vector2 scroll;
        std::string value;
    };
}
