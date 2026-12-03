#ifndef OPENMW_COMPONENTS_TERRAIN_MIPMAPS_H
#define OPENMW_COMPONENTS_TERRAIN_MIPMAPS_H

namespace osg
{
    class Image;
}

namespace Terrain
{
    void generateMipmaps(osg::Image& image);
}

#endif
