/* sha256: SHA-256 hashes (FIPS 180-4), used to check downloaded updates. */
#ifndef SHA256_H
#define SHA256_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t h[8];
    uint64_t len; /* bytes hashed so far */
    unsigned char buf[64];
    size_t nbuf;
} sha256_ctx;

void sha256_init(sha256_ctx *c);
void sha256_update(sha256_ctx *c, const void *data, size_t n);
void sha256_final(sha256_ctx *c, unsigned char out[32]);

/* Hash as 64 lowercase hex chars + NUL. */
void sha256_hex(const void *data, size_t n, char out[65]);
/* Hash of a file's contents. Returns 0, or -1 if it can't be read. */
int sha256_file_hex(const char *path, char out[65]);

#endif
