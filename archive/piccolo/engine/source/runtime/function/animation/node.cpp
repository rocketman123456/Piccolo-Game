#include "runtime/function/animation/node.h"

#include "runtime/core/math/math.h"

namespace Piccolo
{
    //-----------------------------------------------------------------------
    Node::Node(const std::string name) { m_name = name; }
    Node::~Node() = default;
    // Kept for API compatibility: the hierarchy owns no resources to release.
    void Node::clear() {}
    //-----------------------------------------------------------------------
    Node* Node::getParent(void) const { return m_parent; }

    //-----------------------------------------------------------------------
    void Node::setParent(Node* parent)
    {
        m_parent = parent;
        setDirty();
    }
    //-----------------------------------------------------------------------
    void Node::update()
    {
        // Update transforms from parent
        updateDerivedTransform();
        m_is_dirty = false;
    }
    //-----------------------------------------------------------------------
    void Node::updateDerivedTransform(void)
    {
        if (m_parent)
        {
            // Update orientation
            const Quaternion& parentOrientation = m_parent->_getDerivedOrientation();
            {
                // Combine orientation with that of parent
                m_derived_orientation = parentOrientation * m_orientation;
                m_derived_orientation.normalise();
            }

            // Update scale
            const Vector3& parentScale = m_parent->_getDerivedScale();
            {
                // Scale own position by parent scale, NB just combine
                // as equivalent axes, no shearing
                m_derived_scale = parentScale * m_scale;
            }

            // Change position vector based on parent's orientation & scale
            m_derived_position = parentOrientation * (parentScale * m_position);

            // Add altered position vector to parents
            m_derived_position = m_derived_position + m_parent->_getDerivedPosition();
        }
        else
        {
            // Root node, no parent
            m_derived_orientation = m_orientation;
            m_derived_position    = m_position;
            m_derived_scale       = m_scale;
        }
    }

    //-----------------------------------------------------------------------
    const Quaternion& Node::getOrientation() const { return m_orientation; }

    // The hierarchy stores only normalized orientations; re-normalize on write to
    // keep updateDerivedTransform() from accumulating drift across frames.
    //-----------------------------------------------------------------------
    void Node::setOrientation(const Quaternion& q)
    {
        if (q.isNaN())
        {
            m_orientation = Quaternion::IDENTITY;
        }
        else
        {
            m_orientation = q;
            m_orientation.normalise();
        }
        setDirty();
    }
    //-----------------------------------------------------------------------
    void Node::resetOrientation(void)
    {
        m_orientation = Quaternion::IDENTITY;
        setDirty();
    }

    //-----------------------------------------------------------------------
    // A NaN position is stored as-is (matching the loader/gltf behaviour); callers
    // are expected to have validated their data before it reaches the hierarchy.
    void Node::setPosition(const Vector3& pos)
    {
        m_position = pos;
        setDirty();
    }

    //-----------------------------------------------------------------------
    const Vector3& Node::getPosition(void) const { return m_position; }
    //-----------------------------------------------------------------------
    void Node::translate(const Vector3& d, TransformSpace relativeTo)
    {
        switch (relativeTo)
        {
            case TransformSpace::LOCAL:
                // position is relative to parent so transform downwards
                m_position = m_position + m_orientation * d;
                break;
            case TransformSpace::OBJECT:
                // position is relative to parent so transform upwards
                if (m_parent)
                {
                    m_position =
                        m_position + (m_parent->_getDerivedOrientation().inverse() * d) / m_parent->_getDerivedScale();
                }
                else
                {
                    m_position = m_position + d;
                }
                break;
            case TransformSpace::AREN:
                m_position = m_position + d;
                break;
        }
        setDirty();
    }

    //-----------------------------------------------------------------------
    void Node::rotate(const Quaternion& q, TransformSpace relativeTo)
    {
        // Normalize Quaternionernion to avoid drift
        Quaternion qnorm = q;
        qnorm.normalise();

        switch (relativeTo)
        {
            case TransformSpace::AREN:
                // Rotations are normally relative to local axes, transform up
                m_orientation = qnorm * m_orientation;
                break;
            case TransformSpace::OBJECT:
                // Rotations are normally relative to local axes, transform up
                m_orientation = m_orientation * _getDerivedOrientation().inverse() * qnorm * _getDerivedOrientation();
                break;
            case TransformSpace::LOCAL:
                // Note the order of the mult, i.e. q comes after
                m_orientation = m_orientation * qnorm;
                break;
        }
        setDirty();
    }

    // Derived (object-space) transforms are computed by updateDerivedTransform()
    // and are read-only from outside the class.
    const Quaternion& Node::_getDerivedOrientation(void) const { return m_derived_orientation; }
    //-----------------------------------------------------------------------
    const Vector3& Node::_getDerivedPosition(void) const { return m_derived_position; }
    //-----------------------------------------------------------------------
    const Vector3& Node::_getDerivedScale(void) const { return m_derived_scale; }

    const Matrix4x4& Node::_getInverseTpose(void) const { return m_inverse_Tpose; }

    //-----------------------------------------------------------------------
    // See setPosition(): NaN is not filtered here either.
    void Node::setScale(const Vector3& inScale)
    {
        m_scale = inScale;
        setDirty();
    }
    //-----------------------------------------------------------------------
    const Vector3& Node::getScale(void) const { return m_scale; }
    //-----------------------------------------------------------------------
    void Node::scale(const Vector3& inScale)
    {
        m_scale = m_scale * inScale;
        setDirty();
    }
    //-----------------------------------------------------------------------
    const std::string& Node::getName(void) const { return m_name; }
    //-----------------------------------------------------------------------
    void Node::setAsInitialPose(void)
    {
        m_initial_position    = m_position;
        m_initial_orientation = m_orientation;
        m_initial_scale       = m_scale;
    }
    //-----------------------------------------------------------------------
    void Node::resetToInitialPose(void)
    {
        m_position    = m_initial_position;
        m_orientation = m_initial_orientation;
        m_scale       = m_initial_scale;
        setDirty();
    }
    //-----------------------------------------------------------------------
    const Vector3& Node::getInitialPosition(void) const { return m_initial_position; }
    //-----------------------------------------------------------------------
    const Quaternion& Node::getInitialOrientation(void) const { return m_initial_orientation; }
    //-----------------------------------------------------------------------
    const Vector3& Node::getInitialScale(void) const { return m_initial_scale; }
    //-----------------------------------------------------------------------
    void Node::setDirty() { m_is_dirty = true; }

    bool Node::isDirty() const { return m_is_dirty; }
    //---------------------------------------------------------------------
    Bone::Bone() : Node(std::string()) {}

    // Call order: every Bone is initialized before its children, so parents never
    // observe a half-initialized subtree and setDirty() propagates from the root down.
    void Bone::initialize(const RawBone& definition, Bone* parent_bone)
    {
        m_id = definition.index;
        m_name = definition.name;
        setOrientation(definition.binding_pose.m_rotation);
        setPosition(definition.binding_pose.m_position);
        setScale(definition.binding_pose.m_scale);
        m_inverse_Tpose = definition.tpose_matrix;
        setAsInitialPose();
        m_parent = parent_bone;
    }

    void Bone::applyPose(const Quaternion& rotation, const Vector3& scale, const Vector3& position)
    {
        // Animated rotation is local, translation is in parent space. Write the full
        // local pose once instead of resetting and dirtying it after each operation.
        Quaternion normalized = rotation;
        normalized.normalise();
        m_orientation = m_initial_orientation * normalized;
        m_scale       = m_initial_scale * scale;
        m_position    = m_initial_position + position;
        update();
    }

    // Joint matrix = derived(object-space) pose * inverse bind pose. Only the derived
    // members are read, so this is valid only after update()/updateDerivedTransform().
    Matrix4x4_ Bone::skinningMatrix() const
    {
        Matrix4x4 matrix;
        matrix.makeTransform(m_derived_position, m_derived_scale, m_derived_orientation);
        return (m_inverse_Tpose.isAffine() ? matrix.concatenateAffine(m_inverse_Tpose) : matrix * m_inverse_Tpose)
            .toMatrix4x4_();
    }

    size_t Bone::getID(void) const { return m_id; }
} // namespace Piccolo