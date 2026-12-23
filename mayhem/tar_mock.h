#ifndef MAYHEM_TAR_MOCK_H
#define MAYHEM_TAR_MOCK_H
#include <stddef.h>
#include <stdint.h>
int tar(int argc, char *argv[]);                       /* lib/tar.c: the entry point under test */
void tar_mock_reset(const uint8_t *archive, size_t len);/* the "file system" holds exactly one readable file: the archive */
extern char tar_mock_log[4096];                          /* what twritef printed */
extern char tar_mock_created[256];                       /* name of the last file extract created */
extern size_t tar_mock_written;                          /* bytes extract wrote into created files */
extern unsigned char tar_mock_first[16];                 /* first bytes written to the last created file */
extern int tar_mock_fail_open;                           /* 1: fs_open of the archive fails */
extern int tar_mock_fail_create;                         /* 1: fs_open(CREATE) fails */
extern int tar_mock_fail_read;                           /* 1: fs_read returns an error */
#endif
