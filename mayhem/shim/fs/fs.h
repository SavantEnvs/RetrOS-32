/* host shim for <fs/fs.h>: only what lib/tar.c uses; the functions are mocked in mayhem/tar_mock.c. */
#ifndef MAYHEM_SHIM_FS_H
#define MAYHEM_SHIM_FS_H
enum { FS_FILE_FLAG_READ = 1 << 0, FS_FILE_FLAG_WRITE = 1 << 1, FS_FILE_FLAG_EXECUTE = 1 << 2, FS_FILE_FLAG_CREATE = 1 << 3 };
typedef enum { FS_SEEK_START = 0, FS_SEEK_CUR = 1 } fs_seek_flag_t;
int fs_seek(int fd, int offset, fs_seek_flag_t flag);
int fs_open(const char *path, int flags);
int fs_close(int fd);
int fs_read(int fd, void *buf, int size);
int fs_write(int fd, void *buf, int size);
#endif
