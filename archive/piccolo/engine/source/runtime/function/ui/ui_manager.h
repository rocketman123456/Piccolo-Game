#pragma once
#include "ui_document.h"
#include <vector>

namespace Piccolo
{
    // Non-owning. Submit documents each frame, then draw once, before destroying any of them.
    class UIManager
    {
    public:
        enum class Layer { World, HUD, Window, Modal, Tooltip, Drag, Debug };
        void submit(UIDocument& document, Layer layer, Vector2 origin, Vector2 size, float scale = 1);
        void draw();
        static bool capturesMouse();
        static bool capturesKeyboard();

    private:
        struct Entry { UIDocument* doc; Layer layer; Vector2 origin, size; float scale; };
        std::vector<Entry> stack;
        UIDocument* keyboardOwner {};
        UIDocument* dragOwner {};
    };
}
