#include <nxfspolicy.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int sFailures;

static void expectWritable(const char* path, bool expected)
{
    if (nxfspolicyIsWritable(path) != expected)
    {
        ++sFailures;
        printf("FAIL: nxfspolicyIsWritable(\"%s\") should be %s\n", path ? path : "NULL", expected ? "true" : "false");
    }
}

static void expectRoot(const char* root, bool accepted, const char* expectedRoot)
{
    if (nxfspolicySetRoot(root) != accepted || strcmp(nxfspolicyGetRoot(), expectedRoot) != 0)
    {
        ++sFailures;
        printf("FAIL: nxfspolicySetRoot(\"%s\") should be %s with root %s, root is %s\n", root ? root : "NULL",
            accepted ? "accepted" : "rejected", expectedRoot, nxfspolicyGetRoot());
    }
}

static void testWritablePaths(void)
{
    static const char* const paths[] = {
        "/switch/openmw/saves",
        "/switch/openmw/saves/",
        "/switch/openmw/saves/Bob/quicksave.omwsave",
        "/switch/openmw/config",
        "/switch/openmw/config/openmw.cfg",
        "/switch/openmw/config/openmw.log",
        "/switch/openmw/screenshots/screenshot000.png",
        "/switch/openmw/cache/shader-cache/0123456789abcdef",
        "/switch/openmw/profile.bin",
        "/switch/openmw/osg_stats.txt",
        "/switch/openmw/terrain-trace.csv",
        "/SWITCH/OpenMW/Saves/x",
        "//switch//openmw///saves/x",
        "/config/ouncevk/profile.log",
        "/CONFIG/OunceVK/Profile.log",
    };
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i)
        expectWritable(paths[i], true);
}

static void testProtectedPaths(void)
{
    static const char* const paths[] = {
        "",
        "/",
        "/switch",
        "/switch/openmw",
        "/switch/openmw/",
        "/switch/openmw/openmw.nro",
        "/switch/openmw/openmw.cfg",
        "/switch/openmw/defaults.bin",
        "/switch/openmw/icudt70l.dat",
        "/switch/openmw/environment.txt",
        "/switch/openmw/Morrowind.ini",
        "/switch/openmw/pgo-profile.gcfn",
        "/switch/openmw/Morrowind/Morrowind.ini",
        "/switch/openmw/Morrowind/Data Files/Morrowind.esm",
        "/switch/openmw/resources/vfs/openmw.omwscripts",
        "/switch/openmw/data",
        "/switch/openmw/data/Morrowind.esm",
        "/switch/openmw/DATA/morrowind.esm",
        "/switch/openmw/mods/x/plugin.esp",
        "/switch/openmw/saves/../data/Morrowind.esm",
        "/switch/openmw/saves/..",
        "/switch/openmw/saves/./x",
        "/switch/openmw/./saves/x",
        "/switch/openmw/../openmw/saves/x",
        "/switch/openmw/saves\\..\\data",
        "/switch/openmw/saves/x\\..\\..\\data\\Morrowind.esm",
        "/switch/openmw/saves./x",
        "/switch/openmw/saves /x",
        "/switch/openmw/saves/x.",
        "/switch/openmw/saves/x ",
        "/switch/openmw/saves/a:b",
        "/switch/openmw/saves/line\nbreak",
        "/switch/openmw/profile.bin/x",
        "/switch/openmw/terrain-trace.csv/x",
        "/switch/openmw/config.bak/x",
        "/switch/openmwx/saves/x",
        "/switch/openm/saves/x",
        "/switch/saves/x",
        "/switch/hbmenu.nro",
        "/hbmenu.nro",
        "/atmosphere/contents/0100000000000000/exefs.nsp",
        "/config/ouncevk/shader-cache/x",
        "/config/ouncevk",
        "/config/ouncevk/",
        "/config/ouncevk/profile-log.txt",
        "/config/ouncevk/debug-sync.txt",
        "/config/ouncevk/profile.log/x",
        "/config/ouncevk/profile.log.",
        "/config/ouncevk/../ouncevk/profile.log",
        "/config/ouncevk/x/../profile.log",
        "/config/ouncevk\\profile.log",
        "/config/profile.log",
        "/config/other/profile.log",
        "/switch/openmw/profile.log",
        "/kaihen/lib/libounce.so.1",
        "/Nintendo/Contents/registered",
        "switch/openmw/saves/x",
        "saves/x",
        "sdmc:/switch/openmw/saves/x",
        NULL,
    };
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i)
        expectWritable(paths[i], false);
}

static void testDeepPath(void)
{
    const size_t depth = 4096;
    char* const path = malloc(strlen("/switch/openmw/saves") + depth * 2 + 1);
    strcpy(path, "/switch/openmw/saves");
    char* end = path + strlen(path);
    for (size_t i = 0; i < depth; ++i)
    {
        *end++ = '/';
        *end++ = 'a';
    }
    *end = '\0';
    expectWritable(path, false);
    free(path);
}

static void testRoot(void)
{
    expectRoot("/switch/openmw2", true, "/switch/openmw2");
    expectWritable("/switch/openmw2/saves/x", true);
    expectWritable("/switch/openmw/saves/x", false);

    expectRoot(NULL, false, "/switch/openmw2");
    expectRoot("", false, "/switch/openmw2");
    expectRoot("/", false, "/switch/openmw2");
    expectRoot("/switch", false, "/switch/openmw2");
    expectRoot("/switch/a/b", false, "/switch/openmw2");
    expectRoot("/other/openmw", false, "/switch/openmw2");
    expectRoot("switch/openmw", false, "/switch/openmw2");
    expectRoot("/switch/..", false, "/switch/openmw2");
    expectRoot("/switch/.", false, "/switch/openmw2");
    expectRoot("sdmc:/switch/openmw", false, "/switch/openmw2");

    char longRoot[512];
    memset(longRoot, 'a', sizeof(longRoot) - 1);
    memcpy(longRoot, "/switch/", 8);
    longRoot[sizeof(longRoot) - 1] = '\0';
    expectRoot(longRoot, false, "/switch/openmw2");

    expectRoot("//switch//openmw/", true, "/switch/openmw");
}

int main(void)
{
    testWritablePaths();
    testProtectedPaths();
    testDeepPath();
    testRoot();
    testWritablePaths();
    testProtectedPaths();

    if (sFailures != 0)
    {
        printf("%d failures\n", sFailures);
        return 1;
    }
    printf("nxfspolicy: all tests passed\n");
    return 0;
}
