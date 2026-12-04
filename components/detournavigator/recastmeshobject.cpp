#include "recastmeshobject.hpp"

#include <BulletCollision/CollisionShapes/btBoxShape.h>
#include <BulletCollision/CollisionShapes/btCompoundShape.h>
#include <BulletCollision/CollisionShapes/btScaledBvhTriangleMeshShape.h>

#include <algorithm>
#include <cassert>
#include <limits>

namespace DetourNavigator
{
    namespace
    {
        bool updateCompoundObject(
            const btCompoundShape& shape, const AreaType areaType, std::vector<ChildRecastMeshObject>& children)
        {
            assert(static_cast<std::size_t>(shape.getNumChildShapes()) == children.size());
            bool result = false;
            for (int i = 0, num = shape.getNumChildShapes(); i < num; ++i)
            {
                assert(shape.getChildShape(i) == std::addressof(children[static_cast<std::size_t>(i)].getShape()));
                result = children[static_cast<std::size_t>(i)].update(shape.getChildTransform(i), areaType) || result;
            }
            return result;
        }

        std::vector<ChildRecastMeshObject> makeChildrenObjects(const btCompoundShape& shape, const AreaType areaType)
        {
            std::vector<ChildRecastMeshObject> result;
            for (int i = 0, num = shape.getNumChildShapes(); i < num; ++i)
                result.emplace_back(*shape.getChildShape(i), shape.getChildTransform(i), areaType);
            return result;
        }

        std::vector<ChildRecastMeshObject> makeChildrenObjects(const btCollisionShape& shape, const AreaType areaType)
        {
            if (shape.isCompound())
                return makeChildrenObjects(static_cast<const btCompoundShape&>(shape), areaType);
            return {};
        }

        template <class Function>
        void forEachLeaf(const btCollisionShape& shape, const btTransform& transform, Function&& function)
        {
            if (shape.isCompound())
            {
                const btCompoundShape& compound = static_cast<const btCompoundShape&>(shape);
                for (int i = 0, num = compound.getNumChildShapes(); i < num; ++i)
                    forEachLeaf(*compound.getChildShape(i), transform * compound.getChildTransform(i), function);
                return;
            }
            function(shape, transform);
        }

        RecastMeshObjectLeaf makeLeaf(const btCollisionShape& shape, const btTransform& transform)
        {
            RecastMeshObjectLeaf leaf{
                .mType = RecastMeshObjectLeaf::Type::Shape,
                .mShape = &shape,
                .mScaling = shape.getLocalScaling(),
                .mBoxHalfExtents = btVector3(0, 0, 0),
                .mTransform = transform,
                .mLocalAabbMin = btVector3(0, 0, 0),
                .mLocalAabbMax = btVector3(0, 0, 0),
            };
            switch (shape.getShapeType())
            {
                case SCALED_TRIANGLE_MESH_SHAPE_PROXYTYPE:
                {
                    const btBvhTriangleMeshShape& mesh
                        = *static_cast<const btScaledBvhTriangleMeshShape&>(shape).getChildShape();
                    leaf.mType = RecastMeshObjectLeaf::Type::ScaledTriangleMesh;
                    leaf.mShape = &mesh;
                    mesh.getAabb(btTransform::getIdentity(), leaf.mLocalAabbMin, leaf.mLocalAabbMax);
                    break;
                }
                case BOX_SHAPE_PROXYTYPE:
                    leaf.mType = RecastMeshObjectLeaf::Type::Box;
                    leaf.mScaling = btVector3(1, 1, 1);
                    leaf.mBoxHalfExtents = static_cast<const btBoxShape&>(shape).getHalfExtentsWithMargin();
                    leaf.mLocalAabbMin = -leaf.mBoxHalfExtents;
                    leaf.mLocalAabbMax = leaf.mBoxHalfExtents;
                    break;
                default:
                    leaf.mScaling = btVector3(1, 1, 1);
                    shape.getAabb(btTransform::getIdentity(), leaf.mLocalAabbMin, leaf.mLocalAabbMax);
                    break;
            }
            return leaf;
        }

        float getMaxCornerDistance(const RecastMeshObjectLeaf& committed, const RecastMeshObjectLeaf& observed)
        {
            float result = 0;
            for (int i = 0; i < 8; ++i)
            {
                const auto corner = [&](const RecastMeshObjectLeaf& leaf) {
                    const btVector3 local((i & 1) ? leaf.mLocalAabbMax.x() : leaf.mLocalAabbMin.x(),
                        (i & 2) ? leaf.mLocalAabbMax.y() : leaf.mLocalAabbMin.y(),
                        (i & 4) ? leaf.mLocalAabbMax.z() : leaf.mLocalAabbMin.z());
                    return leaf.mTransform(local * leaf.mScaling);
                };
                result = std::max(result, static_cast<float>(corner(committed).distance(corner(observed))));
            }
            return result;
        }
    }

    ChildRecastMeshObject::ChildRecastMeshObject(
        const btCollisionShape& shape, const btTransform& transform, const AreaType areaType)
        : mShape(shape)
        , mTransform(transform)
        , mAreaType(areaType)
        , mLocalScaling(shape.getLocalScaling())
        , mChildren(makeChildrenObjects(shape, mAreaType))
    {
    }

    bool ChildRecastMeshObject::update(const btTransform& transform, const AreaType areaType)
    {
        bool result = false;
        if (!(mTransform == transform))
        {
            mTransform = transform;
            result = true;
        }
        if (mAreaType != areaType)
        {
            mAreaType = areaType;
            result = true;
        }
        if (!(mLocalScaling == mShape.get().getLocalScaling()))
        {
            mLocalScaling = mShape.get().getLocalScaling();
            result = true;
        }
        if (mShape.get().isCompound())
            result = updateCompoundObject(static_cast<const btCompoundShape&>(mShape.get()), mAreaType, mChildren)
                || result;
        return result;
    }

    RecastMeshObjectSnapshot::RecastMeshObjectSnapshot(osg::ref_ptr<const Resource::BulletShapeInstance> instance,
        const btCollisionShape& shape, const btTransform& transform, const ObjectTransform& objectTransform,
        AreaType areaType)
        : mInstance(std::move(instance))
        , mObjectTransform(objectTransform)
        , mAreaType(areaType)
        , mDbCacheable(mInstance == nullptr || !mInstance->isAnimated())
    {
        forEachLeaf(shape, transform, [&](const btCollisionShape& leafShape, const btTransform& leafTransform) {
            mLeaves.push_back(makeLeaf(leafShape, leafTransform));
        });
    }

    float RecastMeshObjectSnapshot::getDisplacement(const btCollisionShape& shape, const btTransform& transform) const
    {
        float result = 0;
        std::size_t index = 0;
        forEachLeaf(shape, transform, [&](const btCollisionShape& leafShape, const btTransform& leafTransform) {
            if (index >= mLeaves.size())
            {
                result = std::numeric_limits<float>::max();
                return;
            }
            result = std::max(result, getMaxCornerDistance(mLeaves[index], makeLeaf(leafShape, leafTransform)));
            ++index;
        });
        if (index != mLeaves.size())
            return std::numeric_limits<float>::max();
        return result;
    }

    RecastMeshObject::RecastMeshObject(
        const CollisionShape& shape, const btTransform& transform, const AreaType areaType)
        : mInstance(shape.getInstance())
        , mImpl(shape.getShape(), transform, areaType)
        , mCommitted(std::make_shared<const RecastMeshObjectSnapshot>(
              mInstance, shape.getShape(), transform, shape.getObjectTransform(), areaType))
    {
    }

    void RecastMeshObject::commit(const ObjectTransform& objectTransform)
    {
        mCommitted = std::make_shared<const RecastMeshObjectSnapshot>(
            mInstance, mImpl.getShape(), mImpl.getTransform(), objectTransform, mImpl.getAreaType());
    }
}
