/* CUT-UP - PNG (see png.h). Squeezed simply: repeats within 32 kB, the fixed code. Written under another name first. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include "png.h"
#include "log.h"
#define OUT 65536
typedef struct { FILE *f; uint8_t o[OUT + 16]; int n, nb, bad; uint32_t bits; } Zip;
static uint32_t T[256];
static uint32_t crc(uint32_t c, const uint8_t *p, size_t n) { if (!T[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t v = i; for (int k = 0; k < 8; k++) v = v & 1 ? 0xedb88320u ^ v >> 1 : v >> 1; T[i] = v; } while (n--) c = T[(c ^ *p++) & 255] ^ c >> 8; return c; }
static void be(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static int box(FILE *f, const char *tag, const uint8_t *d, uint32_t n) { uint8_t h[8], e[4]; be(h, n); memcpy(h + 4, tag, 4); be(e, ~crc(crc(~0u, h + 4, 4), d, n)); return fwrite(h, 1, 8, f) == 8 && fwrite(d, 1, n, f) == n && fwrite(e, 1, 4, f) == 4; }
static void flush(Zip *z) { if (z->n && !box(z->f, "IDAT", z->o, (uint32_t)z->n)) z->bad = 1; z->n = 0; }
static inline void bit(Zip *z, uint32_t v, int n) { z->bits |= v << z->nb; z->nb += n; while (z->nb >= 8) { z->o[z->n++] = (uint8_t)z->bits; z->bits >>= 8; z->nb -= 8; if (z->n >= OUT) flush(z); } }
static uint16_t LC[288]; static uint8_t LN[288], DC[30];
static uint32_t turn(uint32_t v, int n) { uint32_t r = 0; while (n--) r = r << 1 | (v & 1), v >>= 1; return r; }
static void codes(void) { for (int i = 0; i < 288; i++) { int n = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8, v = i < 144 ? 48 + i : i < 256 ? 400 + i - 144 : i < 280 ? i - 256 : 192 + i - 280; LC[i] = (uint16_t)turn((uint32_t)v, n); LN[i] = (uint8_t)n; } for (int i = 0; i < 30; i++) DC[i] = (uint8_t)turn((uint32_t)i, 5); }
static void match(Zip *z, int len, int dist) {
    int c, e; if (len == 258) c = 285, e = 0; else { int l = len - 3; e = 0; while (l >> e >= 8) e++; c = 257 + e * 4 + (l >> e); bit(z, LC[c], LN[c]); if (e) bit(z, (uint32_t)l & ((1u << e) - 1), e); goto d; }
    bit(z, LC[c], LN[c]);
d:  dist--; e = 0; while (dist >> e >= 4) e++; bit(z, DC[e * 2 + (dist >> e)], 5); if (e) bit(z, (uint32_t)dist & ((1u << e) - 1), e);
}
int png_write(const char *path, const uint8_t *rgba, int w, int h, int stride, const char *note, int (*tell)(float, void *), void *u) {
    char tmp[300]; snprintf(tmp, sizeof tmp, "%s.new", path); const int row = w * 4 + 1; size_t all = (size_t)row * h; enum { HS = 1 << 15 };
    Zip *z = calloc(1, sizeof *z); uint8_t *d = malloc(all + 8); int32_t *last = malloc(HS * sizeof *last); FILE *f = z && d && last ? fopen(tmp, "wb") : 0; int ok = f != 0, stop = 0;
    if (ok) {
        for (int y = 0; y < h; y++) d[(size_t)y * row] = 0, memcpy(d + (size_t)y * row + 1, rgba + (size_t)y * stride, (size_t)w * 4);
        uint8_t a[13], p[9], t[220]; be(a, (uint32_t)w); be(a + 4, (uint32_t)h); a[8] = 8; a[9] = 6; a[10] = a[11] = a[12] = 0; be(p, 11811); be(p + 4, 11811); p[8] = 1; int tl = snprintf((char *)t, sizeof t, "Comment%c%.200s", 0, note);
        ok = fwrite("\211PNG\r\n\032\n", 1, 8, f) == 8 && box(f, "IHDR", a, 13) && box(f, "tEXt", t, (uint32_t)tl) && box(f, "pHYs", p, 9);
        z->f = f; codes(); for (int i = 0; i < HS; i++) last[i] = -40000; z->o[z->n++] = 0x78; z->o[z->n++] = 1; bit(z, 3, 3);
        uint32_t s1 = 1, s2 = 0; int told = 0;
        for (size_t i = 0; i < all && !z->bad;) {
            if (tell && (int)(i * 10 / all) > told) { told = (int)(i * 10 / all); if (tell(told / 10.f, u)) { stop = 1; break; } }
            int best = 0, far = 0; if (i + 4 <= all) { uint32_t v; memcpy(&v, d + i, 4); uint32_t k = v * 2654435761u >> 17; long c[3] = {last[k], (long)i - row, (long)i - 4}; last[k] = (int32_t)i;
                size_t most = all - i < 258 ? all - i : 258; for (int q = 0; q < 3; q++) { if (c[q] < 0 || (long)i - c[q] > 32768) continue; const uint8_t *x = d + c[q], *y = d + i; size_t n = 0; while (n + 8 <= most) { uint64_t A, B; memcpy(&A, x + n, 8); memcpy(&B, y + n, 8); if (A != B) { n += (size_t)(__builtin_ctzll(A ^ B) >> 3); goto got; } n += 8; } while (n < most && x[n] == y[n]) n++;
                got: if ((int)n > best) best = (int)n, far = (int)((long)i - c[q]); } }
            int n = best >= 4 ? best : 1; if (best >= 4) match(z, best, far); else bit(z, LC[d[i]], LN[d[i]]);
            for (int k = 0; k < n; k++) { s1 += d[i + k]; if (s1 >= 65521) s1 -= 65521; s2 += s1; if (s2 >= 65521) s2 -= 65521; }
            i += (size_t)n; }
        bit(z, LC[256], LN[256]); if (z->nb) bit(z, 0, 8 - z->nb);
        be(z->o + z->n, s2 << 16 | s1); z->n += 4; flush(z); ok = ok && !stop && !z->bad && box(f, "IEND", a, 0);
        if (fflush(f)) ok = 0;
        if (fsync(fileno(f))) ok = 0;
        if (fclose(f)) ok = 0;
        if (ok && rename(tmp, path)) ok = 0;
        if (!ok) { if (!stop) nlog("cut: couldn't write %s: %s", path, strerror(errno)); remove(tmp); }
    } else nlog("cut: couldn't start %s: %s", path, strerror(errno));
    free(z); free(d); free(last); return ok;
}
