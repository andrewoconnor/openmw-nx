#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include <switch.h>

#include <nxfsguard.h>
#include <nxfspolicy.h>

#define NXFSGUARD_DENIED MAKERESULT(Module_Libnx, LibnxError_BadInput)
#define NXFSGUARD_ALREADY_EXISTS MAKERESULT(2, 2)

static atomic_uint sDeniedCount;
static _Atomic(NxfsguardDenyCallback) sDenyCallback;

Result __real_fsFsCreateFile(FsFileSystem* fs, const char* path, s64 size, u32 option);
Result __real_fsFsDeleteFile(FsFileSystem* fs, const char* path);
Result __real_fsFsCreateDirectory(FsFileSystem* fs, const char* path);
Result __real_fsFsDeleteDirectory(FsFileSystem* fs, const char* path);
Result __real_fsFsDeleteDirectoryRecursively(FsFileSystem* fs, const char* path);
Result __real_fsFsCleanDirectoryRecursively(FsFileSystem* fs, const char* path);
Result __real_fsFsRenameFile(FsFileSystem* fs, const char* from, const char* to);
Result __real_fsFsRenameDirectory(FsFileSystem* fs, const char* from, const char* to);
Result __real_fsFsOpenFile(FsFileSystem* fs, const char* path, u32 mode, FsFile* out);
Result __real_fsFsSetConcatenationFileAttribute(FsFileSystem* fs, const char* path);

void nxfsguardSetDenyCallback(NxfsguardDenyCallback callback)
{
    atomic_store(&sDenyCallback, callback);
}

unsigned nxfsguardGetDeniedCount(void)
{
    return atomic_load(&sDeniedCount);
}

static bool isWritable(FsFileSystem* fs, const char* path)
{
    return fs != NULL && fs == fsdevGetDeviceFileSystem("sdmc") && nxfspolicyIsWritable(path);
}

static Result deny(const char* operation, const char* path)
{
    char copy[FS_MAX_PATH];
    snprintf(copy, sizeof(copy), "%s", path != NULL ? path : "(null)");
    atomic_fetch_add(&sDeniedCount, 1);

    char message[FS_MAX_PATH + 64];
    const int length = snprintf(message, sizeof(message), "nxfsguard: denied %s %s\n", operation, copy);
    if (length > 0)
        svcOutputDebugString(message, strlen(message));
    fputs(message, stderr);

    const NxfsguardDenyCallback callback = atomic_load(&sDenyCallback);
    if (callback != NULL)
        callback(operation, copy);
    return NXFSGUARD_DENIED;
}

Result __wrap_fsFsCreateFile(FsFileSystem* fs, const char* path, s64 size, u32 option)
{
    if (!isWritable(fs, path))
        return deny("create file", path);
    return __real_fsFsCreateFile(fs, path, size, option);
}

Result __wrap_fsFsDeleteFile(FsFileSystem* fs, const char* path)
{
    if (!isWritable(fs, path))
        return deny("delete file", path);
    return __real_fsFsDeleteFile(fs, path);
}

Result __wrap_fsFsCreateDirectory(FsFileSystem* fs, const char* path)
{
    if (!isWritable(fs, path))
    {
        FsDirEntryType type;
        if (fs != NULL && R_SUCCEEDED(fsFsGetEntryType(fs, path, &type)))
            return NXFSGUARD_ALREADY_EXISTS;
        return deny("create directory", path);
    }
    return __real_fsFsCreateDirectory(fs, path);
}

Result __wrap_fsFsDeleteDirectory(FsFileSystem* fs, const char* path)
{
    if (!isWritable(fs, path))
        return deny("delete directory", path);
    return __real_fsFsDeleteDirectory(fs, path);
}

Result __wrap_fsFsDeleteDirectoryRecursively(FsFileSystem* fs, const char* path)
{
    if (!isWritable(fs, path))
        return deny("delete directory recursively", path);
    return __real_fsFsDeleteDirectoryRecursively(fs, path);
}

Result __wrap_fsFsCleanDirectoryRecursively(FsFileSystem* fs, const char* path)
{
    if (!isWritable(fs, path))
        return deny("clean directory", path);
    return __real_fsFsCleanDirectoryRecursively(fs, path);
}

Result __wrap_fsFsRenameFile(FsFileSystem* fs, const char* from, const char* to)
{
    if (!isWritable(fs, from))
        return deny("rename file from", from);
    if (!isWritable(fs, to))
        return deny("rename file to", to);
    return __real_fsFsRenameFile(fs, from, to);
}

Result __wrap_fsFsRenameDirectory(FsFileSystem* fs, const char* from, const char* to)
{
    if (!isWritable(fs, from))
        return deny("rename directory from", from);
    if (!isWritable(fs, to))
        return deny("rename directory to", to);
    return __real_fsFsRenameDirectory(fs, from, to);
}

Result __wrap_fsFsOpenFile(FsFileSystem* fs, const char* path, u32 mode, FsFile* out)
{
    if ((mode & (FsOpenMode_Write | FsOpenMode_Append)) != 0 && !isWritable(fs, path))
        return deny("open for writing", path);
    return __real_fsFsOpenFile(fs, path, mode, out);
}

Result __wrap_fsFsSetConcatenationFileAttribute(FsFileSystem* fs, const char* path)
{
    if (!isWritable(fs, path))
        return deny("set concatenation attribute", path);
    return __real_fsFsSetConcatenationFileAttribute(fs, path);
}
