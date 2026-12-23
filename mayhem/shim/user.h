/* repo user.h typedefs uid_t, which glibc already defines differently: rename it for this header only */
#ifndef MAYHEM_SHIM_USER_H
#define MAYHEM_SHIM_USER_H
#define uid_t kuid_t
#include "../../include/user.h"
#undef uid_t
#endif
