/* Fuzz harness: RetrOS-32 LZ decompressor (lib/lz.c). The stream header (original size, pointer width)
 * is read from the input itself. The input is copied into an exactly-sized heap buffer so ASan sees any
 * read past input_size. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <lib/lz.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    /* Precondition from the stream format (lib/lz.c): __lz_compress writes a 5-byte header (u32 original
     * size, u8 pointer-length width) and __lz_decompress reads it unconditionally, so a stream shorter
     * than the header is not a stream at all. Everything after the header is read unchecked and is fuzzed. */
    if (size < 5) return -1;
    /* Bound on the declared original size (header bytes 0-3). The format puts no limit on it (u32), but
     * __lz_decompress mallocs size*2 and walks `size` positions, so a declared multi-MiB size makes every
     * such input allocate and walk a huge buffer, which starves the fuzzer of iterations without reaching
     * more code. 64 KiB (a 128 KiB output buffer) still exercises every branch; larger sizes are rejected. */
    uint32_t declared;
    memcpy(&declared, data, sizeof declared);
    if (declared > 64 * 1024) return -1;
    uint8_t *in = malloc(size ? size : 1);
    if (!in) return 0;
    if (size) memcpy(in, data, size);

    uint8_t *out = NULL;
    lz_decompress(in, (uint32_t)size, &out);
    free(out);
    free(in);
    return 0;
}
