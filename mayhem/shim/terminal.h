/* host shim for <terminal.h>: twritef writes the kernel terminal; on the host it appends to a bounded log
 * (tar_mock_log, mayhem/tar_mock.c). It is a macro over snprintf, so the formatting (and an over-read by a
 * %s of a non-NUL-terminated field) happens in the calling lib/tar.c line, and ASan blames that line. */
#ifndef MAYHEM_SHIM_TERMINAL_H
#define MAYHEM_SHIM_TERMINAL_H
#include <stdio.h>
#include <string.h>
extern char tar_mock_log[4096];
#define twritef(...) ((void)snprintf(tar_mock_log + strlen(tar_mock_log), sizeof tar_mock_log - strlen(tar_mock_log), __VA_ARGS__))
#endif
