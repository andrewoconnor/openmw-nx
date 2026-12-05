#ifndef NXCRASH_H
#define NXCRASH_H

#ifdef __cplusplus
extern "C" {
#endif

void nxcrashSetLogPath(const char* path);

void nxcrashSetAbortCallback(void (*callback)(void));

#ifdef __cplusplus
}
#endif

#endif
