/* Host shim for RetrOS-32's <libc.h>: the kernel/userland libc is replaced by the host libc so that
 * lib/http.c and lib/lz.c (which only need malloc, string, ctype and sprintf) compile unmodified on x86-64.
 * Found first via -I mayhem/shim; the repo's include/ is added with -idirafter. */
#ifndef MAYHEM_SHIM_LIBC_H
#define MAYHEM_SHIM_LIBC_H
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>
/* http.c logs errors with the OS's printf; silence them on the host. */
#define printf(...) 0
#endif
