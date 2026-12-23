/* host shim for <memory.h> (kernel allocator); kalloc/kfree are mocked in mayhem/tar_mock.c. */
#ifndef MAYHEM_SHIM_MEMORY_H
#define MAYHEM_SHIM_MEMORY_H
#include <stddef.h>
typedef char byte_t;
void *kalloc(int size);
void kfree(void *ptr);
#endif
