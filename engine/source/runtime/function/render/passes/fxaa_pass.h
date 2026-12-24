#pragma once

#include "runtime/function/render/render_pass.h"

namespace Piccolo
{
    class WindowUI;

    struct FXAAPassInitInfo : RenderPassInitInfo
    {
        RHIRenderPass* render_pass;
        RHIImageView*  input_attachment;
        bool allow_bypass {false};
    };

    class FXAAPass : public RenderPass
    {
    public:
        void initialize(const RenderPassInitInfo* init_info) override final;
        void draw() override final;
        void setEnabled(bool enabled) { m_enabled = enabled; }
        bool enabled() const { return m_enabled; }

        void updateAfterFramebufferRecreate(RHIImageView* input_attachment);

    private:
        void setupDescriptorSetLayout();
        void setupPipelines(bool allow_bypass);
        bool m_enabled {true};
        void setupDescriptorSet();
    };
} // namespace Piccolo
