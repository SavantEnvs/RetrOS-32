/* Host mocks for the kernel services lib/tar.c uses (file system calls, allocator, terminal): the archive
 * under test is served as the contents of the one readable file. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tar_mock.h"

#define ARCHIVE_FD 3
#define SINK_FD 4

char tar_mock_log[4096];
char tar_mock_created[256];
size_t tar_mock_written;
int tar_mock_fail_open, tar_mock_fail_create, tar_mock_fail_read;
unsigned char tar_mock_first[16];
static const uint8_t *g_archive;
static size_t g_len, g_pos;

void tar_mock_reset(const uint8_t *archive, size_t len) {
    g_archive = archive; g_len = len; g_pos = 0;
    tar_mock_log[0] = 0; tar_mock_created[0] = 0; tar_mock_written = 0;
    tar_mock_fail_open = tar_mock_fail_create = tar_mock_fail_read = 0;
    memset(tar_mock_first, 0, sizeof tar_mock_first);
}

/* The kernel allocator returns NULL when it cannot satisfy a request (the code under test checks for it);
 * a 32-bit kernel never has more than under a MiB to give. */
void *kalloc(int size) { return (size <= 0 || size > (1 << 20)) ? NULL : malloc((size_t)size); }
void kfree(void *p) { free(p); }

int fs_open(const char *path, int flags) {
    if (flags & 8) { /* FS_FILE_FLAG_CREATE */
        if (tar_mock_fail_create) return -1;
        snprintf(tar_mock_created, sizeof tar_mock_created, "%s", path);
        return SINK_FD;
    }
    return tar_mock_fail_open ? -1 : ARCHIVE_FD;
}
int fs_close(int fd) { (void)fd; return 0; }
int fs_read(int fd, void *buf, int size) {
    if (fd != ARCHIVE_FD || size < 0 || tar_mock_fail_read) return -1;
    size_t avail = g_pos < g_len ? g_len - g_pos : 0;
    size_t n = (size_t)size < avail ? (size_t)size : avail;
    if (n) memcpy(buf, g_archive + g_pos, n);
    g_pos += n;
    return (int)n;
}
int fs_seek(int fd, int offset, int flag) {
    (void)fd; (void)flag;
    /* lib/tar.c only ever seeks forward over a file's data blocks, but it computes the skip as
     * (unsigned)size*512 passed as int, so a garbage size field becomes a backward seek, and honouring
     * that makes tar_list re-read an earlier header forever: a hang in lib/tar.c (recorded in the PR) that
     * would stall every such input. A backward seek is modelled as "at end of file" instead. */
    long p = (long)g_pos + offset;
    g_pos = (offset < 0 || p < 0) ? g_len : (size_t)p;
    return 0;
}
int fs_write(int fd, void *buf, int size) {
    if (fd != SINK_FD || size < 0) return -1;
    if (tar_mock_written == 0) memcpy(tar_mock_first, buf, size < 16 ? (size_t)size : 16);
    tar_mock_written += (size_t)size;
    return size;
}
