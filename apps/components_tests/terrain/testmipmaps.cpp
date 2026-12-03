#include <components/terrain/mipmaps.hpp>

#include <osg/Image>

#include <algorithm>
#include <iterator>

#include <gtest/gtest.h>

namespace
{
    osg::ref_ptr<osg::Image> makeImage(int s, int t)
    {
        osg::ref_ptr<osg::Image> image = new osg::Image;
        image->allocateImage(s, t, 1, GL_ALPHA, GL_UNSIGNED_BYTE);
        for (int i = 0; i < s * t; ++i)
            image->data()[i] = static_cast<unsigned char>(i * 37 % 256);
        return image;
    }

    TEST(TerrainMipmapsTest, BuildsTheFullChain)
    {
        osg::ref_ptr<osg::Image> image = makeImage(34, 34);
        Terrain::generateMipmaps(*image);
        ASSERT_TRUE(image->isMipmap());
        EXPECT_EQ(image->getNumMipmapLevels(), 6u);
        const unsigned int expected[] = { 34 * 34, 34 * 34 + 17 * 17, 34 * 34 + 17 * 17 + 8 * 8,
            34 * 34 + 17 * 17 + 8 * 8 + 4 * 4, 34 * 34 + 17 * 17 + 8 * 8 + 4 * 4 + 2 * 2 };
        for (unsigned int level = 1; level < 6; ++level)
            EXPECT_EQ(image->getMipmapOffset(level), expected[level - 1]);
        EXPECT_EQ(image->getTotalSizeInBytesIncludingMipmaps(), expected[4] + 1u);
        EXPECT_EQ(image->s(), 34);
        EXPECT_EQ(image->t(), 34);
        EXPECT_EQ(image->getPixelFormat(), static_cast<GLenum>(GL_ALPHA));
    }

    TEST(TerrainMipmapsTest, KeepsTheBaseLevel)
    {
        osg::ref_ptr<osg::Image> original = makeImage(6, 6);
        osg::ref_ptr<osg::Image> image = makeImage(6, 6);
        Terrain::generateMipmaps(*image);
        for (int i = 0; i < 36; ++i)
            EXPECT_EQ(image->data()[i], original->data()[i]);
    }

    TEST(TerrainMipmapsTest, AveragesTwoByTwoBlocks)
    {
        osg::ref_ptr<osg::Image> image = new osg::Image;
        image->allocateImage(4, 2, 1, GL_ALPHA, GL_UNSIGNED_BYTE);
        const unsigned char base[] = { 0, 255, 10, 20, 255, 255, 30, 40 };
        std::copy(std::begin(base), std::end(base), image->data());
        Terrain::generateMipmaps(*image);
        ASSERT_EQ(image->getNumMipmapLevels(), 3u);
        const unsigned char* level1 = image->getMipmapData(1);
        EXPECT_EQ(level1[0], 191);
        EXPECT_EQ(level1[1], 25);
        EXPECT_EQ(image->getMipmapData(2)[0], 108);
    }

    TEST(TerrainMipmapsTest, ClampsOddEdges)
    {
        osg::ref_ptr<osg::Image> image = new osg::Image;
        image->allocateImage(3, 1, 1, GL_ALPHA, GL_UNSIGNED_BYTE);
        const unsigned char base[] = { 100, 200, 50 };
        std::copy(std::begin(base), std::end(base), image->data());
        Terrain::generateMipmaps(*image);
        ASSERT_EQ(image->getNumMipmapLevels(), 2u);
        EXPECT_EQ(image->getMipmapData(1)[0], 150);
    }

    TEST(TerrainMipmapsTest, LeavesOtherImagesAlone)
    {
        osg::ref_ptr<osg::Image> rgba = new osg::Image;
        rgba->allocateImage(4, 4, 1, GL_RGBA, GL_UNSIGNED_BYTE);
        Terrain::generateMipmaps(*rgba);
        EXPECT_FALSE(rgba->isMipmap());

        osg::ref_ptr<osg::Image> single = makeImage(1, 1);
        Terrain::generateMipmaps(*single);
        EXPECT_FALSE(single->isMipmap());
    }

    TEST(TerrainMipmapsTest, RunsOnce)
    {
        osg::ref_ptr<osg::Image> image = makeImage(8, 8);
        Terrain::generateMipmaps(*image);
        const unsigned char* data = image->data();
        Terrain::generateMipmaps(*image);
        EXPECT_EQ(image->data(), data);
        EXPECT_EQ(image->getNumMipmapLevels(), 4u);
    }
}
