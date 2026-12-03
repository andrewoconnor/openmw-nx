#include "mipmaps.hpp"

#include <algorithm>
#include <cstring>
#include <vector>

#include <osg/Image>

namespace Terrain
{
    void generateMipmaps(osg::Image& image)
    {
        if (image.isMipmap() || image.data() == nullptr || image.r() != 1 || image.getPixelSizeInBits() != 8
            || image.getPacking() != 1)
            return;

        const int levels = osg::Image::computeNumberOfMipmapLevels(image.s(), image.t());
        if (levels <= 1)
            return;

        std::vector<int> widths{ image.s() };
        std::vector<int> heights{ image.t() };
        osg::Image::MipmapDataType offsets;
        std::size_t total = static_cast<std::size_t>(image.s()) * static_cast<std::size_t>(image.t());
        for (int level = 1; level < levels; ++level)
        {
            widths.push_back(std::max(1, widths.back() / 2));
            heights.push_back(std::max(1, heights.back() / 2));
            offsets.push_back(static_cast<unsigned int>(total));
            total += static_cast<std::size_t>(widths.back()) * static_cast<std::size_t>(heights.back());
        }

        unsigned char* const data = new unsigned char[total];
        std::memcpy(data, image.data(), static_cast<std::size_t>(image.s()) * static_cast<std::size_t>(image.t()));

        const unsigned char* source = data;
        for (int level = 1; level < levels; ++level)
        {
            const int sourceWidth = widths[level - 1];
            const int sourceHeight = heights[level - 1];
            unsigned char* const target = data + offsets[level - 1];
            for (int y = 0; y < heights[level]; ++y)
            {
                const int y0 = std::min(2 * y, sourceHeight - 1);
                const int y1 = std::min(2 * y + 1, sourceHeight - 1);
                for (int x = 0; x < widths[level]; ++x)
                {
                    const int x0 = std::min(2 * x, sourceWidth - 1);
                    const int x1 = std::min(2 * x + 1, sourceWidth - 1);
                    const int sum = source[y0 * sourceWidth + x0] + source[y0 * sourceWidth + x1]
                        + source[y1 * sourceWidth + x0] + source[y1 * sourceWidth + x1];
                    target[y * widths[level] + x] = static_cast<unsigned char>((sum + 2) / 4);
                }
            }
            source = target;
        }

        image.setImage(image.s(), image.t(), 1, image.getInternalTextureFormat(), image.getPixelFormat(),
            image.getDataType(), data, osg::Image::USE_NEW_DELETE, 1);
        image.setMipmapLevels(offsets);
    }
}
