#include "runtime/function/render/render_swap_context.h"

#include <algorithm>
#include <utility>

namespace Piccolo
{
    void GameObjectResourceDesc::add(GameObjectDesc desc) { m_game_object_descs.push_back(std::move(desc)); }

    bool GameObjectResourceDesc::isEmpty() const { return m_game_object_descs.empty(); }

    GameObjectDesc& GameObjectResourceDesc::getNextProcessObject() { return m_game_object_descs.front(); }

    void GameObjectResourceDesc::pop() { m_game_object_descs.pop_front(); }

    void EmitterTransformRequest::add(ParticleEmitterTransformDesc& desc) { m_transform_descs.push_back(desc); }

    unsigned int EmitterTransformRequest::getEmitterCount() const { return m_transform_descs.size(); }

    const ParticleEmitterTransformDesc& EmitterTransformRequest::getNextEmitterTransformDesc(unsigned int index)
    {
        return m_transform_descs[index];
    }

    RenderSwapData& RenderSwapContext::getLogicSwapData() { return m_swap_data[m_logic_swap_data_index]; }

    RenderSwapData& RenderSwapContext::getRenderSwapData() { return m_swap_data[m_render_swap_data_index]; }

    void RenderSwapContext::swapLogicRenderData()
    {
        // The render side has already consumed every request before it becomes writable again.
        if (isReadyToSwap())
            std::swap(m_logic_swap_data_index, m_render_swap_data_index);
    }

    bool RenderSwapContext::isReadyToSwap() const
    {
        const auto& frame = m_swap_data[m_render_swap_data_index];
        return !frame.m_level_resource_desc && !frame.m_game_object_resource_desc && !frame.m_game_object_to_delete &&
               !frame.m_camera_swap_data && !frame.m_particle_submit_request && !frame.m_emitter_tick_request &&
               !frame.m_emitter_transform_request && frame.m_point_lights.empty();
    }

    void RenderSwapData::cancelGameObjectDeletion(GObjectID id)
    {
        // Only component composition can restore a mesh with the same ID before the next swap.
        if (m_game_object_to_delete)
        {
            auto& removed = m_game_object_to_delete->m_game_object_descs;
            removed.erase(std::remove_if(removed.begin(), removed.end(), [&](const GameObjectDesc& previous) {
                return previous.getId() == id;
            }), removed.end());
            if (removed.empty())
                m_game_object_to_delete.reset();
        }
    }

    void RenderSwapData::addDirtyGameObject(GameObjectDesc desc)
    {
        if (!m_game_object_resource_desc)
            m_game_object_resource_desc.emplace();
        m_game_object_resource_desc->add(std::move(desc));
    }

    void RenderSwapData::addDeleteGameObject(GameObjectDesc desc)
    {
        if (!m_game_object_to_delete)
            m_game_object_to_delete.emplace();
        m_game_object_to_delete->add(std::move(desc));
    }

    void RenderSwapData::addNewParticleEmitter(ParticleEmitterID id, const ParticleEmitterDesc& desc)
    {
        if (!m_particle_submit_request)
            m_particle_submit_request.emplace();
        m_particle_submit_request->m_emitter_descs.push_back({id, desc});
    }

    void RenderSwapData::removeParticleEmitter(ParticleEmitterID id)
    {
        if (!m_particle_submit_request)
            m_particle_submit_request.emplace();
        // A creation still on the logic side has never owned a GPU batch.
        auto& pending = m_particle_submit_request->m_emitter_descs;
        auto it = std::find_if(pending.begin(), pending.end(), [id](const auto& emitter) { return emitter.id == id; });
        if (it != pending.end())
            pending.erase(it);
        else
            m_particle_submit_request->m_removed.push_back(id);
    }

    void RenderSwapData::addTickParticleEmitter(ParticleEmitterID id)
    {
        if (!m_emitter_tick_request)
            m_emitter_tick_request.emplace();
        m_emitter_tick_request->m_emitter_indices.push_back(id);
    }

    void RenderSwapData::updateParticleTransform(ParticleEmitterTransformDesc& desc)
    {
        if (!m_emitter_transform_request)
            m_emitter_transform_request.emplace();
        m_emitter_transform_request->add(desc);
    }
} // namespace Piccolo
