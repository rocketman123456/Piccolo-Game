#include "runtime/function/framework/component/particle/particle_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"

#include "runtime/function/global/global_context.h"
#include "runtime/function/particle/particle_manager.h"

#include "runtime/function/render/render_swap_context.h"
#include "runtime/function/render/render_system.h"

namespace Piccolo
{
    void ParticleComponent::postLoadResource(std::weak_ptr<GObject> parent_object)
    {
        m_parent_object = parent_object;

        const auto& particle_manager = g_runtime_global_context.m_particle_manager;
        if (!particle_manager || !g_runtime_global_context.m_render_system)
            return;

        m_local_transform.makeTransform(
            m_particle_res.m_local_translation, Vector3::UNIT_SCALE, m_particle_res.m_local_rotation);
        computeGlobalTransform();

        particle_manager->createParticleEmitter(m_particle_res, m_transform_desc);
    }

    bool ParticleComponent::applyResourceEdit(const Reflection::FieldDescriptor&, std::string&)
    {
        if (m_transform_desc.m_id != k_invalid_particke_emmiter_id)
        {
            removeEmitter();
            postLoadResource(m_parent_object);
        }
        return true;
    }

    void ParticleComponent::computeGlobalTransform()
    {
        TransformComponent* transform_component =
            m_parent_object.lock()->tryGetComponent(TransformComponent);

        Matrix4x4 global_transform_matrix = transform_component->getMatrix() * m_local_transform;

        Vector3    position, scale;
        Quaternion rotation;

        global_transform_matrix.decomposition(position, scale, rotation);

        memcpy(m_transform_desc.m_position.ptr(), position.ptr(), sizeof(float) * 3);
        rotation.toRotationMatrix(m_transform_desc.m_rotation);
    }

    void ParticleComponent::removeEmitter()
    {
        const auto& render = g_runtime_global_context.m_render_system;
        if (render && m_transform_desc.m_id != k_invalid_particke_emmiter_id)
            render->getSwapContext().getLogicSwapData().removeParticleEmitter(m_transform_desc.m_id);
        m_transform_desc.m_id = k_invalid_particke_emmiter_id;
    }

    void ParticleComponent::tick(float delta_time)
    {
        const auto& render = g_runtime_global_context.m_render_system;
        if (!render || m_transform_desc.m_id == k_invalid_particke_emmiter_id)
            return;
        RenderSwapData& logic_swap_data = render->getSwapContext().getLogicSwapData();

        logic_swap_data.addTickParticleEmitter(m_transform_desc.m_id);

        TransformComponent* transform_component = m_parent_object.lock()->tryGetComponent(TransformComponent);
        if (transform_component->isDirty())
        {
            computeGlobalTransform();

            logic_swap_data.updateParticleTransform(m_transform_desc);
        }
    }
}; // namespace Piccolo