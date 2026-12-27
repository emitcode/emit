// The kernels of `kernels.sysl` in C, and what times all three makings of each: by the plain lowering, by the fast one,
// and by clang from the C here. It prints a line for each kernel and size: how many elements, and the nanoseconds each
// takes by the three, the least of many runs, since whatever else the machine does only adds.

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef double f64;
typedef int64_t i64;

// -- the host -----------------------------------------------------------------------------------

void *array_allocate(i64 size, i64 align) {
    (void)align;
    return malloc((size_t)size);
}

void array_release(void *p, i64 size) {
    (void)size;
    free(p);
}

void array_fail(i64 site, const void *operands, i64 cells) {
    (void)operands;
    (void)cells;
    fprintf(stderr, "failed at %lld\n", (long long)site);
    exit(1);
}

// -- the kernels --------------------------------------------------------------------------------

#define NEVER __attribute__((noinline))
#define MADE(ret, name, params) \
    ret name##_plain params;    \
    ret name##_fast params;     \
    NEVER ret name##_c params

// The parameters are those the lowering gives: an array's address, each extent where it is first named, its strides in
// bytes. The C takes the strides to be those of arrays laid out one element after another.
#pragma clang diagnostic ignored "-Wunused-parameter"

MADE(void, axpy, (f64 a, const f64 *restrict x, i64 n, i64 xs, f64 *restrict y, i64 ys)) {
    for (i64 i = 0; i < n; i++) y[i] = a * x[i] + y[i];
}

MADE(f64, dot, (const f64 *restrict x, i64 n, i64 xs, const f64 *restrict y, i64 ys)) {
#pragma clang fp reassociate(on)
    f64 s = 0;

    for (i64 i = 0; i < n; i++) s += x[i] * y[i];

    return s;
}

MADE(void, distance, (const f64 *restrict x, i64 n, i64 xs, const f64 *restrict y, i64 ys, const f64 *restrict u, i64 us,
                      const f64 *restrict v, i64 vs, f64 *restrict o, i64 os)) {
    for (i64 i = 0; i < n; i++) {
        f64 dx = x[i] - u[i], dy = y[i] - v[i];

        o[i] = sqrt(dx * dx + dy * dy);
    }
}

MADE(void, stencil, (const f64 *restrict a, i64 m, i64 as, f64 w, f64 *restrict o, i64 n, i64 os)) {
    for (i64 i = 0; i < n; i++) o[i] = w * (a[i] + a[i + 2]) + a[i + 1];
}

MADE(void, ints, (const i64 *restrict x, i64 n, i64 xs, const i64 *restrict y, i64 ys, const i64 *restrict z, i64 zs,
                  i64 *restrict o, i64 os)) {
    i64 bad = 0;

    for (i64 i = 0; i < n; i++) {
        i64 s, d;

        bad |= __builtin_add_overflow(x[i], y[i], &s);
        bad |= __builtin_sub_overflow(s, z[i], &d);
        bad |= d < 0;
        o[i] = d;
    }

    if (bad) array_fail(0, 0, 0);
}

MADE(void, rows, (const f64 *restrict a, i64 m, i64 n, i64 as0, i64 as1, f64 *restrict o, i64 os)) {
    for (i64 i = 0; i < m; i++) {
#pragma clang fp reassociate(on)
        f64 s = 0;

        for (i64 j = 0; j < n; j++) s += a[i * n + j];

        o[i] = s;
    }
}

MADE(void, columns, (const f64 *restrict a, i64 m, i64 n, i64 as0, i64 as1, f64 *restrict o, i64 os)) {
    for (i64 j = 0; j < n; j++) o[j] = 0;

    for (i64 i = 0; i < m; i++)
        for (i64 j = 0; j < n; j++) o[j] += a[i * n + j];
}

// -- the clock ----------------------------------------------------------------------------------

static double now(void) {
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e9 + t.tv_nsec;
}

static volatile f64 sink;

// The least of `RUNS` times of `COUNT` elements by `call`, in nanoseconds an element.
#define RUNS 25
#define TIMED(call)                                          \
    ({                                                       \
        double least = 1e30;                                 \
        i64 times = total / each > 0 ? total / each : 1;     \
        for (int r = 0; r < RUNS; r++) {                     \
            double from = now();                             \
            for (i64 k = 0; k < times; k++) {                \
                call;                                        \
                __asm__ volatile("" ::: "memory");           \
            }                                                \
            double took = (now() - from) / (times * each);   \
            if (took < least) least = took;                  \
        }                                                    \
        least;                                               \
    })
#define ROW(name, args)                                                                                                \
    do {                                                                                                               \
        double p = TIMED(name##_plain args), f = TIMED(name##_fast args), c = TIMED(name##_c args);                    \
        printf("%-9s %9lld %8.3f %8.3f %8.3f %7.2f %7.2f\n", #name, (long long)each, p, f, c, p / f, f / c);           \
        fflush(stdout);                                                                                                \
    } while (0)

int main(void) {
    static const i64 sizes[] = {1024, 4 << 20};
    static const i64 sides[] = {32, 2048};

    printf("kernel     elements    plain     fast    clang  plain/f fast/cl\n");

    for (int s = 0; s < 2; s++) {
        i64 n = sizes[s], side = sides[s];
        f64 *v[5];
        i64 *w[4];
        i64 total = s == 0 ? 1 << 20 : n, each = n;

        for (int k = 0; k < 5; k++) {
            v[k] = aligned_alloc(64, (size_t)(n + 8) * 8);

            for (i64 i = 0; i < n + 8; i++) v[k][i] = (f64)((i * 7 + k) % 13) * 0.25;
        }

        for (int k = 0; k < 4; k++) {
            w[k] = aligned_alloc(64, (size_t)n * 8);

            for (i64 i = 0; i < n; i++) w[k][i] = k == 2 ? i % 5 : i % 11 + 5;
        }

        ROW(axpy, (0.5, v[0], n, 8, v[1], 8));
        sink = 0;

        {
            double p = TIMED(sink = dot_plain(v[0], n, 8, v[1], 8)), f = TIMED(sink = dot_fast(v[0], n, 8, v[1], 8)),
                   c = TIMED(sink = dot_c(v[0], n, 8, v[1], 8));

            printf("%-9s %9lld %8.3f %8.3f %8.3f %7.2f %7.2f\n", "dot", (long long)n, p, f, c, p / f, f / c);
        }

        ROW(distance, (v[0], n, 8, v[1], 8, v[2], 8, v[3], 8, v[4], 8));
        ROW(stencil, (v[0], n + 2, 8, 0.25, v[4], n, 8));
        ROW(ints, (w[0], n, 8, w[1], 8, w[2], 8, w[3], 8));
        each = side * side;
        ROW(rows, (v[0], side, side, side * 8, 8, v[4], 8));
        ROW(columns, (v[0], side, side, side * 8, 8, v[4], 8));
    }

    return 0;
}
