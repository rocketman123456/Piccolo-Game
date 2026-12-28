#include "runtime/function/particle/particle_manager.h"
#include "runtime/function/particle/emitter_id_allocator.h"
#include "runtime/function/render/passes/particle_pass.h"
#include "runtime/function/render/render_system.h"

#include "runtime/function/global/global_context.h"

#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"

#include <algorithm>
#include <cmath>

namespace Piccolo
{
    void ParticleManager::initialize()
    {
        std::shared_ptr<ConfigManager> config_manager = g_runtime_global_context.m_config_manager;
        if (config_manager == nullptr)
        {
            LOG_ERROR("config_manager is nullptr");
            return;
        }
        std::shared_ptr<AssetManager> asset_manager = g_runtime_global_context.m_asset_manager;
        if (asset_manager == nullptr)
        {
            LOG_ERROR("asset_manager is nullptr");
            return;
        }

        GlobalParticleRes  global_particle_res;
        const std::string& global_particle_res_url = config_manager->getGlobalParticleResUrl();
        asset_manager->loadAsset(global_particle_res_url, global_particle_res);

        if (global_particle_res.m_emit_gap < 0)
        {
            global_particle_res.m_emit_gap = s_default_particle_emit_gap;
        }
        if (global_particle_res.m_emit_gap % 2)
        {
            LOG_ERROR("emit_gap should be multiples of 2");
            global_particle_res.m_emit_gap = s_default_particle_emit_gap;
        }
        if (!(global_particle_res.m_time_step >= 1e-6f) || !std::isfinite(global_particle_res.m_time_step))
        {
            LOG_WARN("Invalid particle time step, using {}", s_default_particle_time_step);
            global_particle_res.m_time_step = s_default_particle_time_step;
        }
        if (!(global_particle_res.m_max_life >= global_particle_res.m_time_step) ||
            !std::isfinite(global_particle_res.m_max_life))
        {
            global_particle_res.m_max_life =
                std::max(global_particle_res.m_time_step, s_default_particle_life_time * s_default_particle_time_step);
        }
        m_global_particle_res = global_particle_res;
    }

    void ParticleManager::createParticleEmitter(const ParticleComponentRes&   particle_res,
                                                ParticleEmitterTransformDesc& transform_desc)
    {
        RenderSwapContext& swap_context = g_runtime_global_context.m_render_system->getSwapContext();
        RenderSwapData&    swap_data    = swap_context.getLogicSwapData();

        transform_desc.m_id = ParticleEmitterIDAllocator::alloc();
        swap_data.addNewParticleEmitter(transform_desc.m_id, ParticleEmitterDesc(particle_res, transform_desc));
    }

    const GlobalParticleRes& ParticleManager::getGlobalParticleRes() { return m_global_particle_res; }
} // namespace Piccolo
