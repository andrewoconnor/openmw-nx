#ifndef NXCOMPAT_H
#define NXCOMPAT_H

#include <switch.h>

#ifdef __cplusplus
extern "C" {
#endif

void nxcompatReserveCores(u64 cores);

u64 nxcompatGetReservedCores(void);

void nxcompatThreadStarted(void);

#ifdef __cplusplus
}
#endif

#endif
