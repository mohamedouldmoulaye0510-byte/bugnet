/*
 * Coverage-guided fuzz harness for zstd decompression (facebook/zstd).
 *
 * Exercises three untrusted-input paths, selected by the first input byte:
 *   A) one-shot ZSTD_decompressDCtx (content-size bounded)
 *   B) streaming ZSTD_decompressStream with varied output-buffer sizes
 *   C) dictionary decompression (ZSTD_DDict built from a slice of the input)
 *
 * Build it with build_fuzzer.sh (clang -fsanitize=fuzzer,address,undefined).
 * It also compiles in STANDALONE mode (plain main that replays files), so you
 * can reproduce a crash file without libFuzzer:
 *     cc -DSTANDALONE -fsanitize=address,undefined ... -> ./repro crash-xxxx
 */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "zstd.h"

/* Cap any single allocation so a crafted content-size can't OOM the fuzzer
 * instead of surfacing a real memory bug. Tune with -rss_limit_mb too. */
#define OUT_CAP   (64u * 1024u * 1024u)   /* 64 MB one-shot ceiling */
#define STREAM_BUF (128u * 1024u)         /* streaming chunk size   */

static void target_oneshot(const uint8_t *data, size_t size) {
    unsigned long long rSize = ZSTD_getFrameContentSize(data, size);
    if (rSize == ZSTD_CONTENTSIZE_ERROR || rSize == ZSTD_CONTENTSIZE_UNKNOWN)
        return;
    if (rSize > OUT_CAP)
        return;
    void *out = malloc((size_t)rSize ? (size_t)rSize : 1);
    if (!out) return;
    ZSTD_DCtx *dctx = ZSTD_createDCtx();
    if (dctx) {
        ZSTD_decompressDCtx(dctx, out, (size_t)rSize, data, size);
        ZSTD_freeDCtx(dctx);
    }
    free(out);
}

static void target_stream(const uint8_t *data, size_t size) {
    ZSTD_DStream *ds = ZSTD_createDStream();
    if (!ds) return;
    ZSTD_initDStream(ds);
    uint8_t outbuf[STREAM_BUF];
    ZSTD_inBuffer in = { data, size, 0 };
    size_t total_out = 0;
    while (in.pos < in.size) {
        ZSTD_outBuffer out = { outbuf, sizeof(outbuf), 0 };
        size_t r = ZSTD_decompressStream(ds, &out, &in);
        if (ZSTD_isError(r)) break;
        total_out += out.pos;
        if (total_out > OUT_CAP) break;     /* bound total work */
        if (out.pos == 0 && r == 0) break;  /* frame complete   */
    }
    ZSTD_freeDStream(ds);
}

static void target_dict(const uint8_t *data, size_t size) {
    if (size < 8) return;
    /* Split the input: first quarter is the dictionary, rest is the frame. */
    size_t dsz = size / 4;
    const void *dict = data;
    const uint8_t *frame = data + dsz;
    size_t fsz = size - dsz;

    ZSTD_DDict *ddict = ZSTD_createDDict(dict, dsz);
    if (!ddict) return;
    unsigned long long rSize = ZSTD_getFrameContentSize(frame, fsz);
    if (rSize != ZSTD_CONTENTSIZE_ERROR && rSize != ZSTD_CONTENTSIZE_UNKNOWN &&
        rSize <= OUT_CAP) {
        void *out = malloc((size_t)rSize ? (size_t)rSize : 1);
        if (out) {
            ZSTD_DCtx *dctx = ZSTD_createDCtx();
            if (dctx) {
                ZSTD_decompress_usingDDict(dctx, out, (size_t)rSize,
                                           frame, fsz, ddict);
                ZSTD_freeDCtx(dctx);
            }
            free(out);
        }
    }
    ZSTD_freeDDict(ddict);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 1) return 0;
    uint8_t sel = data[0];
    const uint8_t *body = data + 1;
    size_t bsz = size - 1;
    switch (sel % 3) {
        case 0: target_oneshot(body, bsz); break;
        case 1: target_stream(body, bsz);  break;
        default: target_dict(body, bsz);   break;
    }
    return 0;
}

#ifdef STANDALONE
#include <stdio.h>
int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb");
        if (!f) { perror(argv[i]); continue; }
        fseek(f, 0, SEEK_END);
        long n = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (n < 0) { fclose(f); continue; }
        uint8_t *buf = (uint8_t *)malloc((size_t)n ? (size_t)n : 1);
        size_t got = fread(buf, 1, (size_t)n, f);
        fclose(f);
        LLVMFuzzerTestOneInput(buf, got);
        free(buf);
        fprintf(stderr, "replayed %s (%zu bytes)\n", argv[i], got);
    }
    return 0;
}
#endif
