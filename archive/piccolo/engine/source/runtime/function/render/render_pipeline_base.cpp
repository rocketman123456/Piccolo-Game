#include "runtime/function/render/render_pipeline_base.h"

namespace Piccolo
{
    void RenderPipelineBase::initializeUIRenderBackend(WindowUI* window_ui)
    {
        m_ui_pass->initializeUIRenderBackend(window_ui);
    }
} // namespace Piccolo
