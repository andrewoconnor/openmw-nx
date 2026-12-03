#include "trace.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <string>

#include <components/debug/debuglog.hpp>

namespace Terrain::Trace
{
    namespace
    {
        struct Record
        {
            std::int64_t mTime;
            std::uint64_t mId;
            std::uint32_t mFrame;
            Event mEvent;
            Values mValues;
        };

        constexpr std::size_t sCapacity = 1 << 16;

        std::unique_ptr<Record[]> sRecords;
        std::size_t sUsed = 0;
        std::size_t sDropped = 0;
        std::mutex sMutex;
        std::string sPath;
        std::chrono::steady_clock::time_point sStart;
    }

    bool enabled()
    {
        return sRecords != nullptr;
    }

    void start()
    {
        const char* const path = std::getenv("OPENMW_TERRAIN_TRACE");
        if (path == nullptr || *path == '\0' || sRecords != nullptr)
            return;
        sPath = path;
        sRecords = std::make_unique_for_overwrite<Record[]>(sCapacity);
        sStart = std::chrono::steady_clock::now();
        Log(Debug::Info) << "Terrain preload trace will be written to: " << sPath;
    }

    std::int64_t now()
    {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - sStart).count();
    }

    void record(Event event, std::int64_t time, std::uint32_t frame, std::uint64_t id, const Values& values)
    {
        if (sRecords == nullptr)
            return;
        const std::lock_guard lock(sMutex);
        if (sUsed == sCapacity)
        {
            ++sDropped;
            return;
        }
        sRecords[sUsed++] = Record{ time, id, frame, event, values };
    }

    void write()
    {
        if (sRecords == nullptr)
            return;
        const std::lock_guard lock(sMutex);
        std::FILE* const file = std::fopen(sPath.c_str(), "w");
        if (file == nullptr)
        {
            Log(Debug::Warning) << "Failed to open the terrain preload trace file: " << sPath;
            return;
        }
        std::fprintf(file, "event,time_ms,frame,id,v0,v1,v2,v3,v4,v5,v6,v7,v8\n");
        for (std::size_t i = 0; i < sUsed; ++i)
        {
            const Record& r = sRecords[i];
            std::fprintf(file, "%c,%.3f,%u,%llu", static_cast<char>(r.mEvent), static_cast<double>(r.mTime) / 1e6,
                r.mFrame, static_cast<unsigned long long>(r.mId));
            for (float v : r.mValues)
                std::fprintf(file, ",%.9g", v);
            std::fputc('\n', file);
        }
        std::fclose(file);
        Log(Debug::Info) << "Terrain preload trace: " << sUsed << " events, " << sDropped << " dropped";
    }
}
