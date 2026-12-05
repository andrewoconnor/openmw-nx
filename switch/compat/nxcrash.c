#include <nxcrash.h>

#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <switch.h>

extern char __start__[];
extern char __rodata_start[];

static char sLogPath[FS_MAX_PATH] = "sdmc:/switch/openmw/config/crash.log";

static void (*sAbortCallback)(void) = NULL;

void __real_abort(void) __attribute__((noreturn));

void nxcrashSetLogPath(const char* path)
{
    snprintf(sLogPath, sizeof(sLogPath), "%s", path);
}

void nxcrashSetAbortCallback(void (*callback)(void))
{
    sAbortCallback = callback;
}

static void writeFormat(int fd, const char* format, ...)
{
    char line[256];
    va_list arguments;
    va_start(arguments, format);
    const int length = vsnprintf(line, sizeof(line), format, arguments);
    va_end(arguments);
    if (length > 0)
        write(fd, line, (size_t)length < sizeof(line) ? (size_t)length : sizeof(line) - 1);
}

static int inImage(u64 value)
{
    return value >= (u64)__start__ && value < (u64)__rodata_start;
}

static void describe(int fd, const char* name, u64 value)
{
    if (inImage(value))
        writeFormat(fd, "%-4s 0x%016lx  openmw.elf+0x%lx\n", name, value, value - (u64)__start__);
    else
        writeFormat(fd, "%-4s 0x%016lx\n", name, value);
}

static void scanStack(int fd, u64 sp)
{
    writeFormat(fd, "\nstack scan (code addresses in the top 16 KiB):\n");
    const u64* stack = (const u64*)(sp & ~(u64)7);
    MemoryInfo info;
    u32 pageInfo = 0;
    if (R_FAILED(svcQueryMemory(&info, &pageInfo, (u64)stack)) || !(info.perm & Perm_R))
    {
        writeFormat(fd, "  stack not readable\n");
        return;
    }
    size_t words = 0x4000 / sizeof(u64);
    const size_t readable = (size_t)((info.addr + info.size - (u64)stack) / sizeof(u64));
    if (readable < words)
        words = readable;
    for (size_t i = 0; i < words; ++i)
        if (inImage(stack[i]))
            writeFormat(fd, "  [sp+0x%04lx] openmw.elf+0x%lx\n", i * sizeof(u64), stack[i] - (u64)__start__);
}

static int openLog(void)
{
    return open(sLogPath, O_WRONLY | O_CREAT | O_TRUNC, 0666);
}

static void writeThread(int fd)
{
    u64 id = 0;
    svcGetThreadId(&id, CUR_THREAD_HANDLE);
    writeFormat(fd, "thread %lu\n", id);
}

void __wrap_abort(void)
{
    void (*const callback)(void) = sAbortCallback;
    sAbortCallback = NULL;
    if (callback != NULL)
        callback();
    const int fd = openLog();
    if (fd >= 0)
    {
        writeFormat(fd, "OpenMW called abort()\n");
        writeThread(fd);
        describe(fd, "from", (u64)__builtin_extract_return_addr(__builtin_return_address(0)));
        u64 sp;
        __asm__ volatile("mov %0, sp" : "=r"(sp));
        scanStack(fd, sp);
        fsync(fd);
        close(fd);
    }
    __real_abort();
}
