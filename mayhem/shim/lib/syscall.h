/* host shim for <lib/syscall.h> (the OS syscall header is not needed on the host). lib/lz.c and lib/http.c
 * include it last. For lib/lz.c only (built with -DMAYHEM_MALLOC_CAP), malloc() fails, returning NULL as
 * lz.c checks, for a request above 256 KiB: RetrOS-32 is a 32-bit OS whose userland heap is a few MiB, and
 * without the bound a header declaring a ~4 GiB size makes nearly every input an 8 GiB allocation and
 * dominates the run. lib/http.c keeps the plain host malloc so none of its allocation paths is cut off. */
#ifndef MAYHEM_SHIM_SYSCALL_H
#define MAYHEM_SHIM_SYSCALL_H
#include <stdlib.h>
#ifdef MAYHEM_MALLOC_CAP
static inline void *mayhem_malloc(size_t n) { return n > ((size_t)256 << 10) ? NULL : malloc(n); }
#define malloc(n) mayhem_malloc(n)
#endif
#endif
