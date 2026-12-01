#include "switch.hpp"

#if defined(__SWITCH__)

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <system_error>

#include <unistd.h>

#include <nxcompat.h>
#include <nxcrash.h>
#include <nxfsguard.h>
#include <nxfspolicy.h>
#include <nxglthread.h>
#include <nxpgo.h>
#include <switch.h>

#include <components/debug/debuglog.hpp>

#include "switchprofiler.hpp"

// Only a build that counts what it executes for profile-guided optimisation has this function (see
// switch/pgo/nxpgo.c). Whether it is there is looked up when the program runs rather than decided when it
// is compiled, so that this file is the same code in the build that takes the counts and in the build
// that is optimised by them.
extern "C" bool nxpgoWriteProfile(const char* path) __attribute__((weak));

namespace Platform::Switch
{
    namespace
    {
        std::filesystem::path findApplicationDirectory()
        {
            // the working directory is where the .nro is, spelled with a device name: "sdmc:/switch/openmw".
            std::error_code ec;
            std::string directory = std::filesystem::current_path(ec).string();
            if (!ec)
            {
                if (const std::size_t colon = directory.find(':'); colon != std::string::npos)
                    directory.erase(0, colon + 1);
                if (!directory.empty() && directory.front() == '/')
                {
                    std::filesystem::path result(directory);
                    if (std::filesystem::exists(result / "openmw.cfg", ec))
                        return result;
                }
            }
            // started from somewhere else
            return "/switch/openmw";
        }

        // The homebrew menu starts programs without a way to give them environment variables, which is how
        // OpenMW, OpenSceneGraph and others take their debugging and profiling options. An optional file
        // next to the executable stands in for that: one NAME=value per line, '#' starts a comment.
        void loadEnvironmentFile(const std::filesystem::path& path)
        {
            std::ifstream file(path);
            std::string line;
            while (std::getline(file, line))
            {
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                const std::size_t equals = line.find('=');
                if (line.empty() || line.front() == '#' || equals == 0 || equals == std::string::npos)
                    continue;
                setenv(line.substr(0, equals).c_str(), line.substr(equals + 1).c_str(), 1);
            }
        }

        constexpr s32 sLowestThreadPriority = 0x3B;

        s32 sMainThreadPriority = 0x2C;

        bool sOpenGLThread = false;

        std::atomic<bool> sProfileAllThreads{ false };

        std::pair<int, int> sResolutionOverride{ 0, 0 };

        void logCurrentThreadCores(std::string_view name)
        {
            s32 priority = -1;
            svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
            s32 preferredCore = -1;
            u64 coreMask = 0;
            svcGetThreadCoreMask(&preferredCore, &coreMask, CUR_THREAD_HANDLE);
            Log(Debug::Info) << "Thread " << name << ": priority 0x" << std::hex << priority << ", cores 0x"
                             << coreMask << std::dec << ", preferred core " << preferredCore << ", running on core "
                             << svcGetCurrentProcessorNumber();
        }

        std::filesystem::path getExecutionCountsPath()
        {
            return getApplicationDirectory() / "pgo-profile.gcfn";
        }

#ifdef __SWITCH2__
        void applyFrameRates()
        {
            const char* value = std::getenv("OPENMW_SWITCH_FRAME_RATES");
            if (value == nullptr)
                value = "0,60,1";
            if (*value == '\0')
                return;

            unsigned at120Hz = 0;
            unsigned at60Hz = 0;
            unsigned vrr = 0;
            char end = '\0';
            if (std::sscanf(value, "%u,%u,%u%c", &at120Hz, &at60Hz, &vrr, &end) != 3 || at120Hz > 120
                || at60Hz > 60 || vrr > 1)
            {
                Log(Debug::Warning) << "Ignoring OPENMW_SWITCH_FRAME_RATES=" << value
                                    << ": expected <fps at 120 Hz>,<fps at 60 Hz>,<VRR 0 or 1>, such as 0,60,1";
                return;
            }

            if (const Result result = nwindowSetFrameRates(nwindowGetDefault(), at120Hz, at60Hz, vrr != 0);
                R_FAILED(result))
                Log(Debug::Warning) << "Failed to set the frame rates: 0x" << std::hex << result;
            else
                Log(Debug::Info) << "Frame rates: " << at120Hz << " fps at 120 Hz, " << at60Hz
                                 << " fps at 60 Hz (0 is every refresh), VRR " << (vrr != 0 ? "allowed" : "declined");
        }
#endif
    }

    const std::filesystem::path& getApplicationDirectory()
    {
        static const std::filesystem::path directory = findApplicationDirectory();
        return directory;
    }

    void init()
    {
        if (!nxfspolicySetRoot(getApplicationDirectory().c_str()))
            throw std::runtime_error("OpenMW has to be installed in a folder directly inside /switch, such as "
                                     "/switch/openmw. It is in "
                + getApplicationDirectory().string());
        nxcrashSetLogPath(("sdmc:" + (getApplicationDirectory() / "config" / "crash.log").string()).c_str());
        nxfsguardSetDenyCallback([](const char* operation, const char* path) {
            Log(Debug::Error) << "Blocked a write outside OpenMW's folders: " << operation << " " << path;
        });
        // Sends stdout and stderr to the PC when started through nxlink, does nothing otherwise.
        if (R_SUCCEEDED(socketInitializeDefault()))
        {
            nxlinkStdio();
            std::atexit(socketExit);
        }

		//idk if this even works
        const AppletType type = appletGetAppletType();
        if (type != AppletType_Application && type != AppletType_SystemApplication)
            throw std::runtime_error(
                "OpenMW needs the full memory of the console.\n\nOpen the homebrew menu by holding R while "
                "starting any game, instead of opening it from the album.");

        svcGetThreadPriority(&sMainThreadPriority, CUR_THREAD_HANDLE);

        loadEnvironmentFile(getApplicationDirectory() / "environment.txt");
        if (const char* test = std::getenv("OPENMW_SWITCH_TEST_CRASH"); test != nullptr && *test == '1')
            std::abort();

        if (const char* reserve = std::getenv("OPENMW_SWITCH_RESERVE_MAIN_CORE");
            reserve == nullptr || std::string_view(reserve) != "0")
        {
            s32 preferredCore = -1;
            u64 coreMask = 0;
            if (R_SUCCEEDED(svcGetThreadCoreMask(&preferredCore, &coreMask, CUR_THREAD_HANDLE)))
                nxcompatReserveCores(coreMask);
        }

        setenv("MESA_SHADER_CACHE_DIR", ("sdmc:" + (getApplicationDirectory() / "cache").string()).c_str(), 0);
#ifdef __SWITCH2__
        applyFrameRates();
#endif

        Profiler::start();
        Profiler::addCurrentThread("main");
        if (const char* threads = std::getenv("OPENMW_SWITCH_PROFILE_THREADS");
            threads != nullptr && std::string_view(threads) == "all")
            sProfileAllThreads = true;

        if (const char* resolution = std::getenv("OPENMW_SWITCH_RESOLUTION"))
        {
            int width = 0;
            int height = 0;
            char end = '\0';
            if (std::sscanf(resolution, "%dx%d%c", &width, &height, &end) == 2 && width >= 320 && height >= 180
                && width <= 3840 && height <= 2160)
                sResolutionOverride = { width, height };
        }

        if (nxpgoWriteProfile != nullptr)
            std::atexit([] { nxpgoWriteProfile(getExecutionCountsPath().c_str()); });

        // ICU loads its data file (icudt*.dat) from this directory.
        setenv("ICU_DATA", getApplicationDirectory().c_str(), 0);

        // OpenSceneGraph only draws on a separate thread when it detects more than one processor, and it
        // does not know how to count them here. There are three cores, so ask for what it does on desktops.
        setenv("OSG_THREADING", "DrawThreadPerContext", 0);

		//a lil bit more performance
        setenv("OSG_GL_ERROR_CHECKING", "OFF", 0);

        // Half the time of the thread that draws goes into Mesa. With this, Mesa does its part on a
        // thread of its own, as it does on other systems when this variable is set.
        setenv("mesa_glthread", "true", 0);
#ifdef __SWITCH2__
        sOpenGLThread = std::string_view(std::getenv("mesa_glthread")) == "true";
#else
        if (std::string_view(std::getenv("mesa_glthread")) == "true")
        {
            nxglthreadSetThreadStartCallback([] { setCurrentThreadPriority(ThreadPriority::Main, "gl"); });
            sOpenGLThread = nxglthreadSetEnabled(true);
        }
#endif
    }

    std::pair<int, int> getDisplaySize()
    {
        if (sResolutionOverride.first != 0)
            return sResolutionOverride;
#ifdef __SWITCH2__
        return { 1920, 1080 };
#else
        // as of the last time the systems messages were read which SDL does whenever it looks for events
        if (appletGetOperationMode() == AppletOperationMode_Handheld)
            return { 1280, sScreenHeight };
        return { 1920, 1080 };
#endif
    }

    void showFatalError(const std::string& title, const std::string& message)
    {
        ErrorApplicationConfig config;
        if (R_SUCCEEDED(errorApplicationCreate(&config, title.c_str(), message.c_str())))
            errorApplicationShow(&config);
    }

    void setCurrentThreadPriority(ThreadPriority priority, std::string_view name)
    {
        s32 value = sLowestThreadPriority;
        if (priority == ThreadPriority::Main)
            value = sMainThreadPriority;
        else if (priority == ThreadPriority::Worker)
            value = std::min(sMainThreadPriority + 1, sLowestThreadPriority);

        if (const Result result = svcSetThreadPriority(CUR_THREAD_HANDLE, value); R_FAILED(result))
            Log(Debug::Warning) << "Failed to set thread priority " << value << ": 0x" << std::hex << result;

        if (!name.empty())
        {
            Profiler::addCurrentThread(name);
            logCurrentThreadCores(name);
        }
    }

    void logSystemInfo()
    {
        u64 processCores = 0;
        if (R_SUCCEEDED(svcGetInfo(&processCores, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0)))
            Log(Debug::Info) << "CPU cores: " << __builtin_popcountll(processCores) << " (mask 0x" << std::hex
                             << processCores << std::dec << "), sysconf reports "
                             << sysconf(_SC_NPROCESSORS_ONLN);
        logCurrentThreadCores("main");
        Log(Debug::Info) << "Cores kept for the main thread: 0x" << std::hex << nxcompatGetReservedCores();

        Log(Debug::Info) << "OpenGL calls run on "
                         << (sOpenGLThread ? "a thread of Mesa's" : "the thread that makes them");

#ifdef __SWITCH2__
        u16 numerator = 0;
        u16 denominator = 0;
        if (R_SUCCEEDED(nwindowGetPresentInterval(nwindowGetDefault(), &numerator, &denominator)))
            Log(Debug::Info) << "Present interval: " << numerator << "/" << denominator << " s";
#endif

        if (nxpgoWriteProfile != nullptr)
            Log(Debug::Info) << "This build counts what it executes for profile-guided optimisation, which "
                                "makes it slow. The counts are written to "
                             << getExecutionCountsPath() << " when the game is quit from its menu.";

        if (R_FAILED(clkrstInitialize()))
            return;

        const auto megahertz = [](PcvModuleId module) {
            ClkrstSession session;
            u32 rate = 0;
            if (R_SUCCEEDED(clkrstOpenSession(&session, module, 3)))
            {
                clkrstGetClockRate(&session, &rate);
                clkrstCloseSession(&session);
            }
            return rate / 1000000.0;
        };
        Log(Debug::Info) << "Clock rates: CPU " << megahertz(PcvModuleId_CpuBus) << " MHz, GPU "
                         << megahertz(PcvModuleId_GPU) << " MHz, memory " << megahertz(PcvModuleId_EMC) << " MHz";
        clkrstExit();
    }
}

extern "C" void nxcompatThreadStarted(void)
{
    static std::atomic<unsigned> next{ 0 };
    if (!Platform::Switch::sProfileAllThreads)
        return;
    char name[16];
    std::snprintf(name, sizeof(name), "~%u", next++);
    Platform::Switch::Profiler::addCurrentThread(name);
}

#endif
