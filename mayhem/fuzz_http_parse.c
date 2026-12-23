/* Fuzz harness: RetrOS-32 HTTP request parser (lib/http.c), the code the webserver and browser apps feed
 * with network data. Drives http_parse, http_is_websocket_upgrade, http_parse_data (multipart and
 * urlencoded bodies) and http_build_response, then frees the request the way tests/http_test.c does. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <lib/http.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    /* http_parse takes a C string: NUL-terminate a copy (the API contract is a string). */
    char *raw = malloc(size + 1);
    if (!raw) return 0;
    memcpy(raw, data, size);
    raw[size] = '\0';

    struct http_request req;
    memset(&req, 0, sizeof(req));

    if (http_parse(raw, &req) == 0) {
        http_is_websocket_upgrade(&req);
        http_parse_data(&req);

        /* Echo the parsed headers back as a response with a small buffer. */
        struct http_response res;
        memset(&res, 0, sizeof(res));
        res.status = (http_error_t)(size ? data[0] % 12 : 0);
        res.headers = req.headers;
        res.body = req.body;
        char out[512];
        http_build_response(&res, out, sizeof(out));
    }

    free(req.path);
    free(req.body);
    if (req.headers) http_kv_destroy(req.headers, 1);
    if (req.params) http_kv_destroy(req.params, 1);
    if (req.data) http_kv_destroy(req.data, 1);
    free(raw);
    return 0;
}
