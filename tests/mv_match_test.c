/* runtime/mv_match.h: a frame's blocks are kept by address for one more frame.
 *   clang -O2 -Wall -I runtime tests/mv_match_test.c -o build/mv_match_test */
#include <stdio.h>
#include "mv_match.h"

int main(void) {
    static MvStore m;
    float a[16] = {1, 0, 0, 5}, b[32] = {2, 0, 0, -40};
    int ok = mv_note(&m, 0x1000, sizeof a, a) == 1 && mv_note(&m, 0x2000, sizeof b, b) == 1 && mv_note(&m, 0x1000, sizeof a, a) == 0;      /* one block per address and frame */
    ok = ok && !mv_note(&m, 0, sizeof a, a) && !mv_note(&m, 0x3000, MV_MAX_BLOCK + 4, a) && !mv_last(&m, 0x1000, sizeof a);      /* not kept; no last frame yet */
    mv_flip(&m);
    float a2[16] = {1, 0, 0, 5.5f};
    ok = ok && mv_note(&m, 0x1400, sizeof a2, a2) == 1;      /* the object's next slot */
    const uint8_t *pa = mv_last(&m, 0x1000, sizeof a), *pb = mv_last(&m, 0x2000, sizeof b);
    ok = ok && pa && !memcmp(pa, a, sizeof a) && pb && !memcmp(pb, b, sizeof b);
    ok = ok && !mv_last(&m, 0x1400, sizeof a2) && !mv_last(&m, 0, 4) && !mv_last(&m, 0x1000, sizeof b);      /* this frame's; none; shorter than asked */
    mv_flip(&m); mv_flip(&m);                      /* two frames on, the blocks are gone */
    ok = ok && !mv_last(&m, 0x1000, sizeof a) && !mv_last(&m, 0x1400, sizeof a2);
    {   /* [issue 42] mv_pair: blocks at another address every frame, found again by key and closeness */
        static MvFr f[2];
        float e1[24] = {1, 0, 0, 10, 0, 1, 0, 0, 0, 0, 1, 0, /* a second matrix */ 1, 0, 0, 3}, e2[24] = {1, 0, 0, 10, 0, 1, 0, 0, 0, 0, 1, 0, 1, 0, 0, -70};      /* two parts: the same first matrix */
        float t1[24] = {1, 0, 0, 500}, fx[24] = {1, 0, 0, 7};
        int fr;
        ok = ok && !mv_pair(&f[1], &f[0], 1, 7, 0x100, 9, sizeof e1, (uint8_t *)e1, &fr) && fr == 1;      /* no last frame */
        ok = ok && !mv_pair(&f[1], &f[0], 1, 7, 0x200, 9, sizeof e2, (uint8_t *)e2, &fr) && fr == 1;
        ok = ok && !mv_pair(&f[1], &f[0], 1, 7, 0x100, 9, sizeof e1, (uint8_t *)e1, &fr) && fr == 0;      /* a second draw with the block */
        ok = ok && !mv_pair(&f[1], &f[0], 1, 8, 0x300, 9, sizeof t1, (uint8_t *)t1, &fr);
        ok = ok && !mv_pair(&f[1], &f[0], 1, 5, 0x400, 1, sizeof fx, (uint8_t *)fx, &fr);
        float n2[24], n1[24]; memcpy(n2, e2, sizeof n2); memcpy(n1, e1, sizeof n1); n2[15] = -71; n1[15] = 3.5f;
        const uint8_t *p2 = mv_pair(&f[0], &f[1], 2, 7, 0x900, 9, sizeof n2, (uint8_t *)n2, &fr);      /* the other order, other addresses */
        const uint8_t *p1 = mv_pair(&f[0], &f[1], 2, 7, 0x800, 9, sizeof n1, (uint8_t *)n1, &fr);
        ok = ok && p2 && !memcmp(p2, e2, sizeof e2) && p1 && !memcmp(p1, e1, sizeof e1);
        ok = ok && !mv_pair(&f[0], &f[1], 2, 5, 0x400, 2, sizeof fx, (uint8_t *)fx, &fr);      /* its vertices changed */
        ok = ok && !mv_pair(&f[0], &f[1], 2, 6, 0x500, 9, sizeof t1, (uint8_t *)t1, &fr);      /* a new object */
        ok = ok && !mv_pair(&f[1], &f[0], 4, 7, 0x100, 9, sizeof e1, (uint8_t *)e1, &fr);      /* frame 3 was not drawn */
        free(f[0].e); free(f[0].d); free(f[1].e); free(f[1].d);
    }
    puts(ok ? "mv_match_test: ok" : "mv_match_test: FAILED");
    return !ok;
}
