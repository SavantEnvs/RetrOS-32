/* Fuzz harness: RetrOS-32 tar reader (lib/tar.c), reached through its public entry point tar(argc, argv),
 * the shell command. The kernel file system and allocator are mocked (tar_mock.c): the opened tar file
 * contains the fuzz bytes. The first input byte picks -x (extract) or -t (list); the rest is the archive. */
#include <stddef.h>
#include <stdint.h>
#include "tar_mock.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 1) return -1;  /* need the option byte */
    /* Byte 0 selects the command-line shape and the failures the kernel can return, so the option parsing,
     * usage and error branches of tar() are exercised too: bits 0-1 option (-x, -t, -c, -z), bit 2 drops
     * the '-', bit 3 gives a wrong argc, bits 4-5 make fs_open / create fail. (fs_read failure is not modelled: tar_list/tar_extract keep
     * the unsigned result of fs_read, so -1 reads as a huge length and the loop never ends, a hang in
     * lib/tar.c that would otherwise stall every such input.) */
    static const char *const opts[4] = {"-x", "-t", "-c", "-z"};
    const char *opt = opts[data[0] & 3];
    if (data[0] & 4) opt++;
    char *argv[3] = {"tar", (char *)opt, "archive.tar"};
    tar_mock_reset(data + 1, size - 1);
    tar_mock_fail_open = (data[0] >> 4) & 1;
    tar_mock_fail_create = (data[0] >> 5) & 1;
    tar((data[0] & 8) ? 2 : 3, argv);
    return 0;
}
