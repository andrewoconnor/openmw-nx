#include "nxfspolicy.h"

#include <stddef.h>
#include <string.h>

#define NXFSPOLICY_ROOT_MAX 256
#define NXFSPOLICY_MAX_COMPONENTS 1024

typedef struct
{
    const char* start;
    size_t length;
} Component;

static char sRoot[NXFSPOLICY_ROOT_MAX] = "/switch/openmw";

static const char* const sWritableDirectories[] = { "config", "saves", "screenshots", "cache" };

static const char* const sWritableFiles[] = { "profile.bin", "osg_stats.txt", "terrain-trace.csv" };

static const char* const sDriverProfileLog[] = { "config", "ouncevk", "profile.log" };

static char toLower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

static bool componentsEqual(Component a, Component b)
{
    if (a.length != b.length)
        return false;
    for (size_t i = 0; i < a.length; ++i)
        if (toLower(a.start[i]) != toLower(b.start[i]))
            return false;
    return true;
}

static bool componentIs(Component component, const char* name)
{
    const Component other = { name, strlen(name) };
    return componentsEqual(component, other);
}

static bool componentIsSafe(Component component)
{
    if (componentIs(component, ".") || componentIs(component, ".."))
        return false;
    const char last = component.start[component.length - 1];
    return last != '.' && last != ' ';
}

static int split(const char* path, Component* out, int max)
{
    if (path == NULL || path[0] != '/')
        return -1;

    int count = 0;
    const char* p = path;
    while (*p != '\0')
    {
        while (*p == '/')
            ++p;
        if (*p == '\0')
            break;

        const char* const start = p;
        while (*p != '\0' && *p != '/')
        {
            const unsigned char c = (unsigned char)*p;
            if (c < 0x20 || c == 0x7f || c == '\\' || c == ':')
                return -1;
            ++p;
        }

        const Component component = { start, (size_t)(p - start) };
        if (!componentIsSafe(component) || count == NXFSPOLICY_MAX_COMPONENTS)
            return -1;
        if (count < max)
            out[count] = component;
        ++count;
    }
    return count;
}

bool nxfspolicySetRoot(const char* root)
{
    Component components[2];
    if (root == NULL || strlen(root) >= sizeof(sRoot) || split(root, components, 2) != 2
        || !componentIs(components[0], "switch"))
        return false;

    memcpy(sRoot, "/switch/", 8);
    memcpy(sRoot + 8, components[1].start, components[1].length);
    sRoot[8 + components[1].length] = '\0';
    return true;
}

const char* nxfspolicyGetRoot(void)
{
    return sRoot;
}

bool nxfspolicyIsWritable(const char* path)
{
    Component root[2];
    Component components[3];
    if (split(sRoot, root, 2) != 2)
        return false;

    const int count = split(path, components, 3);
    if (count == 3 && componentIs(components[0], sDriverProfileLog[0])
        && componentIs(components[1], sDriverProfileLog[1]) && componentIs(components[2], sDriverProfileLog[2]))
        return true;

    if (count < 3 || !componentsEqual(components[0], root[0]) || !componentsEqual(components[1], root[1]))
        return false;

    for (size_t i = 0; i < sizeof(sWritableDirectories) / sizeof(sWritableDirectories[0]); ++i)
        if (componentIs(components[2], sWritableDirectories[i]))
            return true;

    if (count == 3)
        for (size_t i = 0; i < sizeof(sWritableFiles) / sizeof(sWritableFiles[0]); ++i)
            if (componentIs(components[2], sWritableFiles[i]))
                return true;

    return false;
}
