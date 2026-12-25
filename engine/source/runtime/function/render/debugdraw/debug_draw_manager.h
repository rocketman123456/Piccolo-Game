#pragma once

#include "runtime/function/render/interface/rhi.h"
#include "debug_draw_pipeline.h"
#include "debug_draw_buffer.h"
#include "runtime/function/render/render_resource.h"
#include "debug_draw_context.h"
#include "debug_draw_font.h"


namespace Piccolo
{
    class DebugDrawManager
    {
    public:
        DebugDrawManager() {};
        void initialize(const std::shared_ptr<RHI>& rhi, const std::filesystem::path& font_path);
        void preparePassData(std::shared_ptr<RenderResourceBase> render_resource);
        void clear();
        void tick(float delta_time);
        void updateAfterRecreateSwapchain();
        DebugDrawGroup* tryGetOrCreateDebugDrawGroup(const std::string& name);
        
        void setPhysicsOnly(bool enabled) { m_physics_only = enabled; }
        bool physicsOnly() const { return m_physics_only; }
        void drawCollisions(const DebugDrawPipelineBase& depth, const DebugDrawPipelineBase& faces,
                            const DebugDrawPipelineBase& edges);
        void draw(uint32_t current_swapchain_image_index);
        ~DebugDrawManager();

    private:
        void swapDataToRender();
        void prepareDrawBuffer();
        void drawPointLineTriangleBox(uint32_t current_swapchain_image_index);
        void drawWireFrameObject(uint32_t current_swapchain_image_index);
        
        std::mutex m_mutex;
        std::shared_ptr<RHI> m_rhi = nullptr;
        DebugDrawPipeline* m_debug_draw_pipeline[DebugDrawPipelineType::_debug_draw_pipeline_type_count] = {};
        
        DebugDrawAllocator* m_buffer_allocator = nullptr;

        DebugDrawContext m_debug_draw_context;

        DebugDrawGroup m_debug_draw_group_for_render;
        std::vector<DebugDrawVertex> m_staging_vertices;

        DebugDrawFont m_font;

        Matrix4x4 m_proj_view_matrix;
        
        size_t m_point_start_offset;
        size_t m_point_end_offset;
        size_t m_line_start_offset;
        size_t m_line_end_offset;
        size_t m_triangle_start_offset;
        size_t m_triangle_end_offset;
        size_t m_no_depth_test_point_start_offset;
        size_t m_no_depth_test_point_end_offset;
        size_t m_no_depth_test_line_start_offset;
        size_t m_no_depth_test_line_end_offset;
        size_t m_no_depth_test_triangle_start_offset;
        size_t m_no_depth_test_triangle_end_offset;
        size_t m_text_start_offset;
        size_t m_text_end_offset;
        bool m_physics_only {};
        size_t m_collision_faces_offset {};
        size_t m_collision_end_offset {};
    };

}
