# OpenMW for Nintendo Switch 2 (homebrew)

An unofficial port of OpenMW 0.51 to Nintendo Switch 2 homebrew under kaiHEN. It's built with the
[Ounce devkit](https://github.com/ouncebrew/ounce-devkit): libounce in place of libnx, and OunceVK for
OpenGL, which is Zink on Mesa's NVK driver. The OpenMW project doesn't support it.

It started as Seamus McGrath's Switch 1 port. The build, the container and the packaging are in
[openmw-nx2](https://github.com/andrewoconnor/openmw-nx2).

## Building

You need devkitPro, with libounce and OunceVK installed from the `[ounce]` pacman repository, and
these devkitPro packages:

    switch-sdl2 switch-ffmpeg switch-openal-soft switch-lz4 switch-freetype
    switch-libpng switch-libjpeg-turbo switch-liblua51 switch-bzip2 switch-zlib

Then run:

    switch/build.sh

The result is in `build-switch2/sdcard`. OpenSceneGraph, MyGUI, Bullet, Recast, Boost, ICU, SQLite and
yaml-cpp are downloaded and built as part of the build. Linking needs more than 4 GB of memory.

## Installing

1. Copy the contents of `build-switch2/sdcard` to the root of the SD card. This creates
   `switch/openmw`. Nothing in it is user data, so the same step updates an existing installation.
2. Copy your Morrowind folder, the one with `Morrowind.ini` and `Data Files` in it, into
   `switch/openmw`, for example as `switch/openmw/Morrowind`. OpenMW finds the folder by its
   `Data Files`.
3. Open the homebrew menu **by holding R while starting a game**, then start OpenMW.

On first start, OpenMW writes `switch/openmw/config/openmw.cfg`. It lists Morrowind, plus Tribunal
and Bloodmoon if they are present, and imports the game settings from `Morrowind.ini`. Delete that
file to have it written again. Saves are in `switch/openmw/saves`.

Paths in `openmw.cfg` are written without the `sdmc:` prefix, for example
`data="/switch/openmw/mods/something"`.

The log is in `switch/openmw/config/openmw.log`.

## Display and controller

- **Resolution:** the game draws at 1920x1080, in handheld mode and in the dock. The
  interface is laid out for 720 lines and drawn one and a half times as large.
- **Refresh rate:** in handheld mode it runs at up to 120 Hz, with variable refresh (VRR).
  A 60 Hz TV stays at 60 Hz.
- **Buttons** go by what is written on them: where the game says A, it means the button marked A.
- **Camera:** the vertical camera speed is 0.66 of the horizontal one (`camera y multiplier`). The
  vertical field of view is 60° and the horizontal one 91°, so at 0.66 the picture moves across the
  screen at the same speed in both directions.

## Performance

All figures are from the benchmark in `openmw-nx2`: a minute of turning at a Vivec waterfront, in
handheld mode, where the CPU runs at 1100 MHz and the GPU at 561 MHz. With the defaults below and a
`navmesh.db`, it runs at 76 fps. These made a measurable difference:

- **120 Hz with VRR.** At a fixed 60 Hz, the game can't go above 60 fps. With VRR, frames are shown as
  soon as they are ready, so the frame rate varies smoothly between 60 and 120.
- **Refraction off.** It costs about 3.7 ms a frame on the GPU: 62 fps with it, 76 fps without.
  Reflections stay on.
- **`-O3`.** The main and draw threads are 8–14% faster than with devkitPro's `-O2`.
- **Compressed render targets.** A fix in `openmw-nx2`'s OunceVK patches lets NVK compress colour
  render targets. With shadows on, the benchmark went from 63 to 70 fps.
- **Shadow map reuse** (`shadow update interval = 2`). Shadow maps are culled and drawn every second
  frame, and the two cull buffers share them, so they are never more than one frame old. With
  shadows on, 70 to 80 fps. The reuse comes from kartoffels123's work for OpenMW, with two fixes: the
  valid region of each shadow map follows the current camera, and the buffers share maps.
- **MSAA through the post-processor.** The window is single-sampled, because the Switch's EGL has none
  with multisampling. The scene is drawn multisampled into the post-processor's framebuffer. 2x,
  together with alpha-to-coverage and 2048 shadow maps, took the benchmark from 80 to 76 fps. With 4x
  it ran at 67 fps, with the GPU the limit.
- **`navmesh.db` and `min update interval ms = 5000`.** See [Navigation mesh](#navigation-mesh).

These defaults differ from OpenMW's, and are baked into `defaults.bin` (see
`cmake/SwitchPackage.cmake`):
- `vsync mode = 1`, `controller menus = true`;
- `distant terrain = true`, water `shader = true`, water `small feature culling pixel size = 40`;
- `camera y multiplier = 0.66`;
- `lighting method = shaders`, `transparent postpass = false`, `maximum light distance = 4096`, Lua
  `gc steps per frame = 25`;
- `antialiasing = 2`, `antialias alpha test = true`;
- shadows on, from objects, actors and the player, not terrain: `number of shadow maps = 2`,
  `maximum shadow map distance = 4096`, `shadow map resolution = 2048`,
  `shadow update interval = 2`;
- the navmesh disk cache read from `switch/openmw/navmesh.db`, never written
  (`enable nav mesh disk cache = true`, `write to navmeshdb = false`), and
  `min update interval ms = 5000`.

An override names a setting as it appears in `files/settings-default.cfg`. A name that appears in more
than one section takes the section, as in `[Water] small feature culling pixel size=40`.

## Navigation mesh

Without `navmesh.db`, OpenMW builds every navmesh tile after each load, which keeps a CPU core busy
for minutes. A `navmesh.db` made on a PC saves that work:

1. On a PC, install OpenMW 0.51.0 with the same Morrowind data and content files as on the console.
2. Run `openmw-navmeshtool --process-interior-cells`. It writes `navmesh.db` to OpenMW's user data
   folder.
3. Copy `navmesh.db` to `switch/openmw`.

The game opens the file read-only and immutable (`Sqlite3::makeImmutableDb`): the port refuses writes
to `switch/openmw`, and libnx has no file locks, so an ordinary SQLite open fails there. Tiles that
are not in the file are built at run time, as before. At a Vivec waterfront, 585 of 709 tiles came
from a file made on a PC, and the game loaded 1.8 s faster.

`min update interval ms = 5000` limits how often a tile is built again after an object in it moves.
Vivec's banners turn all the time, and at OpenMW's 250 ms they kept a core busy. It only changes how
soon AI routes take a moved door or banner into account. Collision does not depend on it.

## Where OpenMW writes

OpenMW writes to these places inside its own folder on the SD card:

- `config/`, `saves/`, `screenshots/` and `cache/`. The graphics driver's shader cache is in
  `cache/shader-cache`.
- `profile.bin`, `osg_stats.txt` and `terrain-trace.csv`, the profiling files described below.

Outside its folder, it writes one file: `sdmc:/config/ouncevk/profile.log`, the graphics driver's
profile log. The driver only writes it when `sdmc:/config/ouncevk/profile-log.txt` exists.

Everything else is read-only to it. That includes the game data, mods, `openmw.nro`, `openmw.cfg`,
`resources/`, and the rest of the SD card.
- **Install folder:** it has to be directly inside `/switch`, such as `/switch/openmw`.
- **Enforcement:** `compat/nxfsguard.c` applies the rules to all code in the program, including
  OpenSceneGraph, SDL, FFmpeg and the graphics driver. It checks every request to create, delete,
  rename or write a file or folder, and refuses the ones outside those places.
- **Log:** each refusal is written to the log as "Blocked a write outside OpenMW's folders".
- **Reading** is not restricted.

## Environment variables

The homebrew menu can't pass environment variables, so OpenMW reads them from an optional file,
`switch/openmw/environment.txt`: one `NAME=value` per line. Lines starting with `#` are ignored.

    # Show the frame rate. 2 adds the profiler bars, as pressing F3 twice does on a PC.
    OPENMW_SWITCH_SHOW_STATS=1

    # Record per-frame timings, to be read on a PC with scripts/osg_stats.py. Leave out "gpu": waiting
    # for the GPU timers stalls the thread that draws and makes the frames uneven.
    OPENMW_OSG_STATS_FILE=/switch/openmw/osg_stats.txt
    OPENMW_OSG_STATS_LIST=event;frame_rate;update;engine;rendering

    # Sample what the threads are doing, to be read on a PC with switch/profile.py and the openmw.elf of
    # the same build. "all" samples every thread, not only the named ones. Unnamed threads appear as
    # ~0, ~1 and so on.
    OPENMW_SWITCH_PROFILE=/switch/openmw/profile.bin
    OPENMW_SWITCH_PROFILE_THREADS=all

    # Record terrain preload requests, chunk builds and the chunks each view first draws, to be read on a
    # PC with scripts/analyze-terrain-trace.py from the openmw-nx2 repository.
    OPENMW_TERRAIN_TRACE=/switch/openmw/terrain-trace.csv

    # Also preload terrain from the third-person camera position, rounded to a 128-unit grid: "floor"
    # rounds down, as upstream does for a detached camera, and "nearest" rounds to the nearest point.
    OPENMW_TERRAIN_PRELOAD_CAMERA=nearest

    # Let cameras take over a finished terrain preload view within 150 units, instead of choosing and
    # building their own chunks.
    OPENMW_TERRAIN_PRELOAD_TAKEOVER=1

    # Distance in units a camera can move before its terrain view is rebuilt. The default is 150.
    OPENMW_TERRAIN_REUSE_DISTANCE=512

    # Decode and upload every sound effect record while the game data loads, up to the sound buffer
    # cache's minimum size. The log reports what was loaded, how long it took and the heap it used.
    OPENMW_SOUND_PRELOAD=1

    # With shadow update interval 2 and two shadow maps, render one shadow map per frame, alternating,
    # instead of both every second frame.
    OPENMW_SHADOW_STAGGER=1

    # Frames per second at 120 Hz and at 60 Hz, and whether to allow VRR, for nwindowSetFrameRates.
    # 0 presents every refresh. 0,60,1 is the default. An empty value presents once every 1/60 s.
    OPENMW_SWITCH_FRAME_RATES=0,60,1

    # Call abort() at startup, to check that config/crash.log is written.
    OPENMW_SWITCH_TEST_CRASH=1

    # Have OpenSceneGraph check for OpenGL errors and report them in the log.
    OSG_GL_ERROR_CHECKING=ONCE_PER_FRAME

The profiling files are written when the game is quit from its own menu.

## How the port is put together

- **`cmake/`:** build setup, hooked into the top-level `CMakeLists.txt` behind `NINTENDO_SWITCH`.
  `SwitchToolchain.cmake` wraps libounce's `Switch2.cmake`. OpenGL comes from OunceVK's `libEGL.a`,
  which exports every OpenGL function.
- **`compat/nxcompat.c`:** the POSIX functions devkitA64's C library lacks (`dlopen` and friends,
  `sysconf`), and wrappers for three that behave differently:
  - `pthread_create`: libnx's default stack is 128 KiB, so the wrapper raises it. It also lets the
    profiler register each thread.
  - `rename`: it doesn't replace an existing file.
  - SDL's thread priorities: SDL leaves its audio thread at the lowest one.
- **`compat/nxfsguard.c` and `compat/nxfspolicy.c`:** restrict writes to OpenMW's folders. The linker
  sends libnx's file system calls through `nxfsguard.c` (`--wrap` in `cmake/SwitchPackage.cmake`).
  `tests/nxfspolicy_test.c` tests the rules on a PC.
- **`compat/nxcrash.c`:** writes `config/crash.log` when the program calls `abort()`. The log has the
  caller and the code addresses on the stack, as offsets into `openmw.elf`.
- **`CMakeLists.txt`:** builds the above, plus Boost.ProgramOptions and ICU, which devkitPro doesn't
  package.
- **`sdcard/`:** files shipped on the SD card.
- **`__SWITCH__`:** guards every change to OpenMW itself.
- **Threads:** libnx starts every thread but the main one at the lowest priority.
  `Platform::Switch::setCurrentThreadPriority` raises them:
  - the thread that draws, to the main thread's priority;
  - the physics, Lua and music workers, to just below it;
  - SDL's audio thread, to above it.

  Every other thread stays at the lowest priority.
