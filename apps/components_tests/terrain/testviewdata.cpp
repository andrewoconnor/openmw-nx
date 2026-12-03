#include <components/terrain/quadtreenode.hpp>
#include <components/terrain/viewdata.hpp>

#include <osg/Group>

#include <gtest/gtest.h>

namespace
{
    using namespace Terrain;

    const osg::Vec4i grid(-1, -1, 2, 2);

    struct TerrainViewDataMapTest : ::testing::Test
    {
        osg::ref_ptr<ViewDataMap> mMap = new ViewDataMap;
        osg::ref_ptr<QuadTreeNode> mNode = new QuadTreeNode(nullptr, Root, 1.f, osg::Vec2f(0.5f, 0.5f));
        osg::ref_ptr<osg::Group> mViewer = new osg::Group;
        osg::ref_ptr<ViewData> mPreloaded = new ViewData;

        void preloadAt(const osg::Vec3f& viewPoint, const osg::Vec4i& activeGrid = grid)
        {
            mPreloaded->setViewPoint(viewPoint);
            mPreloaded->setActiveGrid(activeGrid);
            mPreloaded->add(mNode);
            mPreloaded->getEntry(0).mRenderingNode = new osg::Group;
        }

        void publish() { publish(mMap->getWorldUpdateRevision()); }

        void publish(unsigned int revision)
        {
            const ViewData* views[] = { mPreloaded.get() };
            mMap->publishViews(views, revision);
        }
    };

    TEST_F(TerrainViewDataMapTest, TakesOverNearbyPublishedView)
    {
        preloadAt(osg::Vec3f(0, 0, 0));
        publish();
        bool needsUpdate = true;
        ViewData* vd = mMap->getViewData(mViewer, osg::Vec3f(100, 0, 0), grid, needsUpdate);
        EXPECT_FALSE(needsUpdate);
        EXPECT_EQ(mMap->getLastCopySource(), ViewDataMap::CopySource::PreloadedView);
        EXPECT_EQ(vd->getViewPoint(), osg::Vec3f(0, 0, 0));
        ASSERT_EQ(vd->getNumEntries(), 1u);
        EXPECT_EQ(vd->getEntry(0).mRenderingNode, mPreloaded->getEntry(0).mRenderingNode);
    }

    TEST_F(TerrainViewDataMapTest, PublishedViewIsACopy)
    {
        preloadAt(osg::Vec3f(0, 0, 0));
        publish();
        mPreloaded->reset();
        mPreloaded->setViewPoint(osg::Vec3f(10000, 0, 0));
        bool needsUpdate = true;
        ViewData* vd = mMap->getViewData(mViewer, osg::Vec3f(100, 0, 0), grid, needsUpdate);
        EXPECT_FALSE(needsUpdate);
        EXPECT_EQ(vd->getNumEntries(), 1u);
    }

    TEST_F(TerrainViewDataMapTest, IgnoresDistantPublishedView)
    {
        preloadAt(osg::Vec3f(0, 0, 0));
        publish();
        bool needsUpdate = false;
        mMap->getViewData(mViewer, osg::Vec3f(mMap->getReuseDistance() + 1, 0, 0), grid, needsUpdate);
        EXPECT_TRUE(needsUpdate);
        EXPECT_EQ(mMap->getLastCopySource(), ViewDataMap::CopySource::None);
    }

    TEST_F(TerrainViewDataMapTest, IgnoresPublishedViewForAnotherGrid)
    {
        preloadAt(osg::Vec3f(0, 0, 0), osg::Vec4i(0, 0, 3, 3));
        publish();
        bool needsUpdate = false;
        mMap->getViewData(mViewer, osg::Vec3f(10, 0, 0), grid, needsUpdate);
        EXPECT_TRUE(needsUpdate);
    }

    TEST_F(TerrainViewDataMapTest, DropsViewsPreloadedBeforeARebuild)
    {
        preloadAt(osg::Vec3f(0, 0, 0));
        const unsigned int revision = mMap->getWorldUpdateRevision();
        mMap->rebuildViews();
        publish(revision);
        EXPECT_EQ(mMap->getNumPublishedViews(), 0u);
    }

    TEST_F(TerrainViewDataMapTest, RebuildClearsPublishedViews)
    {
        preloadAt(osg::Vec3f(0, 0, 0));
        publish();
        ASSERT_EQ(mMap->getNumPublishedViews(), 1u);
        mMap->rebuildViews();
        EXPECT_EQ(mMap->getNumPublishedViews(), 0u);
        bool needsUpdate = false;
        mMap->getViewData(mViewer, osg::Vec3f(10, 0, 0), grid, needsUpdate);
        EXPECT_TRUE(needsUpdate);
    }

    TEST_F(TerrainViewDataMapTest, SkipsEmptyViews)
    {
        mPreloaded->setViewPoint(osg::Vec3f(0, 0, 0));
        mPreloaded->setActiveGrid(grid);
        publish();
        EXPECT_EQ(mMap->getNumPublishedViews(), 0u);
    }
}
