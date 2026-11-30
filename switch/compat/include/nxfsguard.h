#ifndef NXFSGUARD_H
#define NXFSGUARD_H

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*NxfsguardDenyCallback)(const char* operation, const char* path);

void nxfsguardSetDenyCallback(NxfsguardDenyCallback callback);

unsigned nxfsguardGetDeniedCount(void);

#ifdef __cplusplus
}
#endif

#endif
