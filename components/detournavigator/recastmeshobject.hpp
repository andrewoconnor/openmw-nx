#ifndef OPENMW_COMPONENTS_DETOURNAVIGATOR_RECASTMESHOBJECT_H
#define OPENMW_COMPONENTS_DETOURNAVIGATOR_RECASTMESHOBJECT_H

#include "areatype.hpp"
#include "objecttransform.hpp"

#include <components/resource/bulletshape.hpp>

#include <LinearMath/btTransform.h>

#include <osg/ref_ptr>

#include <functional>
#include <memory>
#include <vector>

class btCollisionShape;
class btCompoundShape;

namespace DetourNavigator
{
    class CollisionShape
    {
    public:
        CollisionShape(osg::ref_ptr<const Resource::BulletShapeInstance> instance, const btCollisionShape& shape,
            const ObjectTransform& transform)
            : mInstance(std::move(instance))
            , mShape(shape)
            , mObjectTransform(transform)
        {
        }

        const osg::ref_ptr<const Resource::BulletShapeInstance>& getInstance() const { return mInstance; }
        const btCollisionShape& getShape() const { return mShape; }
        const ObjectTransform& getObjectTransform() const { return mObjectTransform; }

    private:
        osg::ref_ptr<const Resource::BulletShapeInstance> mInstance;
        std::reference_wrapper<const btCollisionShape> mShape;
        ObjectTransform mObjectTransform;
    };

    class ChildRecastMeshObject
    {
    public:
        ChildRecastMeshObject(const btCollisionShape& shape, const btTransform& transform, const AreaType areaType);

        bool update(const btTransform& transform, const AreaType areaType);

        const btCollisionShape& getShape() const { return mShape; }

        const btTransform& getTransform() const { return mTransform; }

        AreaType getAreaType() const { return mAreaType; }

    private:
        std::reference_wrapper<const btCollisionShape> mShape;
        btTransform mTransform;
        AreaType mAreaType;
        btVector3 mLocalScaling;
        std::vector<ChildRecastMeshObject> mChildren;
    };

    struct RecastMeshObjectLeaf
    {
        enum class Type
        {
            ScaledTriangleMesh,
            Box,
            Shape,
        };

        Type mType;
        const btCollisionShape* mShape;
        btVector3 mScaling;
        btVector3 mBoxHalfExtents;
        btTransform mTransform;
        btVector3 mLocalAabbMin;
        btVector3 mLocalAabbMax;
    };

    class RecastMeshObjectSnapshot
    {
    public:
        RecastMeshObjectSnapshot(osg::ref_ptr<const Resource::BulletShapeInstance> instance,
            const btCollisionShape& shape, const btTransform& transform, const ObjectTransform& objectTransform,
            AreaType areaType);

        const osg::ref_ptr<const Resource::BulletShapeInstance>& getInstance() const { return mInstance; }

        const ObjectTransform& getObjectTransform() const { return mObjectTransform; }

        AreaType getAreaType() const { return mAreaType; }

        const std::vector<RecastMeshObjectLeaf>& getLeaves() const { return mLeaves; }

        bool isDbCacheable() const { return mDbCacheable; }

        float getDisplacement(const btCollisionShape& shape, const btTransform& transform) const;

    private:
        osg::ref_ptr<const Resource::BulletShapeInstance> mInstance;
        ObjectTransform mObjectTransform;
        AreaType mAreaType;
        std::vector<RecastMeshObjectLeaf> mLeaves;
        bool mDbCacheable;
    };

    class RecastMeshObject
    {
    public:
        RecastMeshObject(const CollisionShape& shape, const btTransform& transform, const AreaType areaType);

        bool update(const btTransform& transform, const AreaType areaType) { return mImpl.update(transform, areaType); }

        void commit(const ObjectTransform& objectTransform);

        const std::shared_ptr<const RecastMeshObjectSnapshot>& getCommitted() const { return mCommitted; }

        float getDisplacement() const { return mCommitted->getDisplacement(mImpl.getShape(), mImpl.getTransform()); }

        const osg::ref_ptr<const Resource::BulletShapeInstance>& getInstance() const { return mInstance; }

        const btCollisionShape& getShape() const { return mImpl.getShape(); }

        const btTransform& getTransform() const { return mImpl.getTransform(); }

        AreaType getAreaType() const { return mImpl.getAreaType(); }

        const ObjectTransform& getObjectTransform() const { return mCommitted->getObjectTransform(); }

    private:
        osg::ref_ptr<const Resource::BulletShapeInstance> mInstance;
        ChildRecastMeshObject mImpl;
        std::shared_ptr<const RecastMeshObjectSnapshot> mCommitted;
    };
}

#endif
