#pragma once

#include "runtime/core/math/vector2.h"

#include <memory>
#include <string>
#include <functional>

namespace Piccolo
{
    class EditorAssetTool;
    class EditorUI;
    class PiccoloEngine;

    class PiccoloEditor 
    {
        friend class EditorUI;

    public:
        void setGameOverlay(std::function<bool(float,float,float,float)> draw);
        void setAssetTool(std::unique_ptr<EditorAssetTool> tool);
        PiccoloEditor();
        virtual ~PiccoloEditor();

        void initialize(PiccoloEngine* engine_runtime, bool smoke = false, const std::string& target = {});
        bool smokePassed() const;
        void clear();

        void run();

    protected:
        std::shared_ptr<EditorUI> m_editor_ui;
        PiccoloEngine* m_engine_runtime{ nullptr };
    };
} // namespace Piccolo
