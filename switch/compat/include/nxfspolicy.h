#ifndef NXFSPOLICY_H
#define NXFSPOLICY_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

bool nxfspolicySetRoot(const char* root);

const char* nxfspolicyGetRoot(void);

bool nxfspolicyIsWritable(const char* path);

#ifdef __cplusplus
}
#endif

#endif
