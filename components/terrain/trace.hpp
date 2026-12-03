#ifndef OPENMW_COMPONENTS_TERRAIN_TRACE_H
#define OPENMW_COMPONENTS_TERRAIN_TRACE_H

#include <array>
#include <cstdint>

namespace Terrain::Trace
{
    enum class Event : char
    {
        Camera = 'P',
        Deferred = 'D',
        Request = 'Q',
        PreloadBegin = 'S',
        PreloadEnd = 'E',
        ViewUpdate = 'V',
        Use = 'U',
        Build = 'B',
        Publish = 'T',
    };

    using Values = std::array<float, 9>;

    bool enabled();

    void start();

    std::int64_t now();

    void record(Event event, std::int64_t time, std::uint32_t frame, std::uint64_t id, const Values& values);

    void write();
}

#endif
