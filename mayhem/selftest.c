/* Known-answer functional tests for lib/http.c and lib/lz.c, built with the project's normal flags. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <lib/http.h>
#include <lib/lz.h>
#include "tar_mock.h"
#undef printf   /* the shim silences printf for http.c; the test needs it */

static int passed, failed;
#define CHECK(c, name) do { if (c) { passed++; } else { failed++; printf("FAIL: %s\n", name); } } while (0)

static void cleanup(struct http_request *r) {
    free(r->path); free(r->body);
    if (r->headers) http_kv_destroy(r->headers, 1);
    if (r->params) http_kv_destroy(r->params, 1);
    if (r->data) http_kv_destroy(r->data, 1);
}

int main(void) {
    struct http_request r;

    memset(&r, 0, sizeof r);
    CHECK(http_parse("GET /search?q=test&lang=en HTTP/1.1\r\nHost: example.com\r\nConnection: keep-alive\r\n\r\n", &r) == 0, "get parses");
    CHECK(r.method == HTTP_GET && r.version == HTTP_VERSION_1_1, "get method/version");
    CHECK(r.path && strcmp(r.path, "/search") == 0, "path stripped of query");
    CHECK(http_kv_size(r.params) == 2, "two params");
    CHECK(http_kv_get(r.params, "q") && strcmp(http_kv_get(r.params, "q"), "test") == 0, "param q");
    CHECK(http_kv_get(r.params, "lang") && strcmp(http_kv_get(r.params, "lang"), "en") == 0, "param lang");
    CHECK(http_kv_get(r.headers, "Host") && strcmp(http_kv_get(r.headers, "Host"), "example.com") == 0, "Host header");
    CHECK(r.keep_alive == 1 && r.close == 0, "keep-alive");
    cleanup(&r);

    memset(&r, 0, sizeof r);
    CHECK(http_parse("POST /f HTTP/1.1\r\nHost: h\r\nContent-Type: application/x-www-form-urlencoded\r\nContent-Length: 7\r\nConnection: close\r\n\r\na=1&b=2", &r) == 0, "post parses");
    CHECK(r.method == HTTP_POST && r.content_length == 7 && r.close == 1, "post fields");
    CHECK(r.body && strcmp(r.body, "a=1&b=2") == 0, "post body");
    CHECK(http_parse_data(&r) == 0, "parse_data urlencoded");
    CHECK(http_kv_get(r.data, "a") && strcmp(http_kv_get(r.data, "a"), "1") == 0, "form a");
    CHECK(http_kv_get(r.data, "b") && strcmp(http_kv_get(r.data, "b"), "2") == 0, "form b");
    cleanup(&r);

    memset(&r, 0, sizeof r);
    CHECK(http_parse("POST /u HTTP/1.1\r\nHost: h\r\nContent-Type: multipart/form-data; boundary=XYZ\r\n\r\n"
                     "--XYZ\r\nContent-Disposition: form-data; name=\"title\"\r\n\r\nhello\r\n--XYZ--\r\n", &r) == 0, "multipart parses");
    CHECK(http_parse_data(&r) == 0, "parse_data multipart");
    CHECK(http_kv_get(r.data, "title") && strcmp(http_kv_get(r.data, "title"), "hello") == 0, "multipart field");
    cleanup(&r);

    memset(&r, 0, sizeof r);
    CHECK(http_parse("GET / HTTP/1.1\r\nHost: h\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n\r\n", &r) == 0, "ws parses");
    CHECK(http_is_websocket_upgrade(&r) == 1 && r.websocket == 1, "websocket upgrade");
    cleanup(&r);

    memset(&r, 0, sizeof r);
    CHECK(http_parse("GET / HTTP/1.1\r\nAccept: x\r\n\r\n", &r) == -1 && r.status == HTTP_400_BAD_REQUEST, "missing Host rejected");
    cleanup(&r);

    memset(&r, 0, sizeof r);
    char longreq[600];
    strcpy(longreq, "GET /");
    memset(longreq + 5, 'a', 300);
    strcpy(longreq + 305, " HTTP/1.1\r\nHost: h\r\n\r\n");
    CHECK(http_parse(longreq, &r) == -1 && r.status == HTTP_414_URI_TOO_LONG, "long URI rejected");
    cleanup(&r);

    memset(&r, 0, sizeof r);
    CHECK(http_parse("FOO", &r) == -1, "garbage rejected");
    cleanup(&r);

    struct http_response res;
    memset(&res, 0, sizeof res);
    res.status = HTTP_200_OK;
    res.body = "hi";
    char out[256];
    int n = http_build_response(&res, out, sizeof out);
    const char *want = "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nhi";
    CHECK(n == (int)strlen(want) && strcmp(out, want) == 0, "build_response exact bytes");
    char tiny[8];
    CHECK(http_build_response(&res, tiny, sizeof tiny) == -1, "build_response overflow refused");

    /* LZ: size=9, ptr width 5; literals a,b,c, then a 5-byte copy from 3 back, then literal c. */
    uint8_t comp[] = {9,0,0,0, 5,
                      0,0,'a', 0,0,'b', 0,0,'c', (3 << 5 | 4) & 0xff, (3 << 5 | 4) >> 8, 'c'};
    uint8_t *dec = NULL;
    uint32_t dn = lz_decompress(comp, sizeof comp, &dec);
    CHECK(dn == 9 && dec && memcmp(dec, "abcabcabc", 9) == 0, "lz known-answer decompress");
    free(dec);

    const char *msg = "hello hello hello hello world";
    size_t ml = strlen(msg);
    uint8_t *src = malloc(ml + 8);
    memset(src, 0, ml + 8);
    memcpy(src, msg, ml);
    uint8_t *c = NULL;
    uint32_t cn = lz_compress(src, (uint32_t)ml, &c, 0);
    CHECK(cn > 0 && c && *(uint32_t *)c == ml && c[4] == 5, "lz compress header");
    dec = NULL;
    dn = lz_decompress(c, cn, &dec);
    CHECK(dn == ml && dec && memcmp(dec, msg, ml) == 0, "lz roundtrip");
    free(dec); free(c); free(src);


    /* tar: one 512-byte header for "hello.txt" (5 bytes, octal size "00000000005") + one data block. */
    {
        static uint8_t arc[1024 + 1024];
        memset(arc, 0, sizeof arc);
        strcpy((char *)arc, "hello.txt");
        strcpy((char *)arc + 100, "0000644");
        strcpy((char *)arc + 124, "00000000005");
        memcpy(arc + 512, "hello", 5);
        char *argv_t[3] = {"tar", "-t", "a.tar"};
        tar_mock_reset(arc, sizeof arc);
        CHECK(tar(3, argv_t) == 0, "tar -t returns 0");
        CHECK(strstr(tar_mock_log, "File: hello.txt (512 bytes)") != NULL, "tar -t lists name and size");
        char *argv_x[3] = {"tar", "-x", "a.tar"};
        tar_mock_reset(arc, sizeof arc);
        CHECK(tar(3, argv_x) == 0, "tar -x returns 0");
        CHECK(strcmp(tar_mock_created, "hello.txt") == 0, "tar -x creates hello.txt");
        CHECK(tar_mock_written == 512 && memcmp(tar_mock_first, "hello", 5) == 0, "tar -x writes the file block");
        char *argv_bad[3] = {"tar", "x", "a.tar"};
        tar_mock_reset(arc, sizeof arc);
        CHECK(tar(3, argv_bad) == 1, "tar rejects option without dash");
    }

    printf("SELFTEST passed=%d failed=%d\n", passed, failed);
    return failed ? 1 : 0;
}
