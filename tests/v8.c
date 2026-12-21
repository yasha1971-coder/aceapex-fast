/* v8.c - header version 8 (ACEAPEX docs/FORMAT_FAST.md 7: absolute-source commands, an XXH3-64 per block; written by
 * libaceapex level 26, read here). The archives of tests/v8/ are libaceapex's regression inputs (its verify/repro/fast8).
 *   f8_*.aet  five archives of level 26: decoded, XXH3 of the output == the header's, every block digest right
 *             (axfast_check_blocks), 200 ranges == slices of the output; printed: size and FNV-1a of the output, the same on
 *             every target (qemu-aarch64, -m32, big-endian s390x).
 *   hb_base   one hand-built block with every command form == hb_base.raw.
 *   hb_*      hb_base with one rule of the format broken: each must be refused by axfast_decompress (no checksum involved).
 *   flips     2000 one-byte flips of the three-block archive: a decode that axfast_check_blocks accepts, and a range read that
 *             succeeds, must be the original bytes.
 * Usage: v8 DIR [list of the hb_*.aet files]   Exit 0 = all right. */
#include "axfast.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned char* rd(const char* dir, const char* name, size_t* n) {
    char p[1024]; FILE* f; long L; unsigned char* b;
    snprintf(p, sizeof p, "%s/%s", dir, name); f = fopen(p, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); L = ftell(f); fseek(f, 0, SEEK_SET);
    b = (unsigned char*)malloc(L > 0 ? (size_t)L : 1); if (L > 0 && fread(b, 1, (size_t)L, f) != (size_t)L) { free(b); b = 0; }
    fclose(f); *n = (size_t)L; return b;
}
static uint32_t rnd(uint64_t* s) { *s = *s * 6364136223846793005ull + 1442695040888963407ull; return (uint32_t)(*s >> 33); }
int main(int argc, char** argv) {
    static const char* fx[] = {"f8_n1k2.aet", "f8_n129k2.aet", "f8_n65537k0.aet", "f8_n1048577k3.aet", "f8_n2097275k1.aet"};
    int bad = 0, i, k; unsigned char *big = 0, *bigo = 0; size_t bign = 0, bigz = 0;
    if (argc < 2) return 2;
    for (i = 0; i < 5; i++) {
        size_t zn = 0; unsigned char* z = rd(argv[1], fx[i], &zn); int64_t n, d; unsigned char* o; int ok; uint64_t s = 11 + (uint64_t)i;
        unsigned long long h = 1469598103934665603ull; int64_t j;
        if (!z) { printf("%s MISSING\n", fx[i]); bad++; continue; }
        n = axfast_original_size(z, zn); o = (unsigned char*)malloc(n > 0 ? (size_t)n : 1);
        d = n > 0 ? axfast_decompress(z, zn, o, (size_t)n) : -9;
        ok = d == n && n > 0 && axfast_xxh3(o, (size_t)n) == axfast_stored_xxh3(z, zn) && axfast_check_blocks(z, zn, o, (size_t)n) == 1;
        ok = ok && axfast_decompress(z, zn, o, (size_t)n - 1) == AXFAST_ERR_BUFFER && axfast_decompress(z, zn - 1, o, (size_t)n) == AXFAST_ERR_DATA;
        if (ok) { unsigned char* w = (unsigned char*)malloc(70000);
            for (k = 0; k < 200 && ok; k++) { const uint64_t cap = k % 5 ? 4096 : 70000, len = 1 + rnd(&s) % ((uint64_t)n < cap ? (uint64_t)n : cap), off = rnd(&s) % ((uint64_t)n - len + 1);
                ok = axfast_decompress_range(z, zn, off, len, w, (size_t)len) == (int64_t)len && !memcmp(w, o + off, (size_t)len); }
            ok = ok && axfast_decompress_range(z, zn, (uint64_t)n, 1, w, 1) == AXFAST_ERR_DATA && axfast_decompress_range(z, zn, (uint64_t)n, 0, w, 1) == 0;
            free(w); }
        for (j = 0; j < n; j++) h = (h ^ o[j]) * 1099511628211ull;
        printf("%s %lld B fnv %016llx %s\n", fx[i], (long long)n, h, ok ? "ok" : "FAIL"); bad += !ok;
        if (i == 4 && ok) { big = z; bigz = zn; bigo = o; bign = (size_t)n; } else { free(z); free(o); }
    }
    {   size_t zn = 0, rn = 0; unsigned char *z = rd(argv[1], "hb_base.aet", &zn), *r = rd(argv[1], "hb_base.raw", &rn), o[512]; int ok;
        ok = z && r && rn <= sizeof o && axfast_decompress(z, zn, o, rn) == (int64_t)rn && !memcmp(o, r, rn) && axfast_check_blocks(z, zn, o, rn) == 1;
        printf("hb_base %s\n", ok ? "ok" : "FAIL"); bad += !ok; free(z); free(r); }
    {   int refused = 0, mut = 0;
        for (i = 2; i < argc; i++) { size_t zn = 0; const char* nm = strrchr(argv[i], '/'); unsigned char* z; unsigned char o[1024];
            nm = nm ? nm + 1 : argv[i]; if (!strcmp(nm, "hb_base.aet")) continue;
            z = rd(argv[1], nm, &zn); mut++;
            if (z && axfast_decompress(z, zn, o, sizeof o) < 0) refused++; else printf("%s ACCEPTED\n", nm);
            free(z); }
        printf("one-rule mutants refused %d/%d\n", refused, mut); bad += refused != mut || mut < 30; }
    if (big) { int silent = 0, refused = 0, same = 0; uint64_t s = 4242; unsigned char *m = (unsigned char*)malloc(bigz), *o = (unsigned char*)malloc(bign), w[512];
        for (i = 0; i < 2000; i++) { int wrong = 0, ref = 0, good = 0; int64_t d; static const uint64_t offs[3] = {1000, 1048576 - 100, 2097152 - 200};
            memcpy(m, big, bigz); m[i < 200 ? rnd(&s) % 400 : rnd(&s) % bigz] ^= (unsigned char)(1u << (rnd(&s) % 8));
            d = axfast_decompress(m, bigz, o, bign);
            if (d < 0 || !axfast_check_blocks(m, bigz, o, (size_t)d)) ref = 1; else if (d == (int64_t)bign && !memcmp(o, bigo, bign)) good = 1; else wrong = 1;
            for (k = 0; k < 3; k++) { d = axfast_decompress_range(m, bigz, offs[k], 300, w, 300);
                if (d < 0) ref = 1; else if (d == 300 && !memcmp(w, bigo + offs[k], 300)) good = 1; else wrong = 1; }
            if (wrong) silent++; else if (ref) refused++; else if (good) same++; }
        printf("flips 2000: silent %d refused %d right %d\n", silent, refused, same); bad += silent != 0; free(m); free(o); }
    else { printf("flips: the three-block archive did not decode\n"); bad++; }
    free(big); free(bigo);
    printf(bad ? "v8 FAIL (%d)\n" : "v8 ok\n", bad);
    return bad != 0;
}
