// The host of array functions run as machine code: their memory, their failures, and what becomes of each run.
//
// It reads runs from standard input, one word after another:
//
//     run <function> <arguments>
//     v <low> <high>          a value, 128 bits in hexadecimal
//     o <bytes> <hex>         an object of that many bytes, aligned to 16
//     a <argument> <offset>   the address of another argument's object
//
// and answers each on one line: `ret` and the results' cells, or `fail` with the site and its operands' cells; then
// `left` and how many buffers nobody released; `hurt` where memory around an object or a buffer was written; and `o` with
// the bytes of each object. A cell is 16 bytes, in the order they lie.

#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GUARD 64
#define CELLS 64
#define MARK 0xA5

typedef void entry(void *args, void *results);

extern entry *const array_entries[];
extern const int array_results[];

static jmp_buf out;
static long failed_at;
static unsigned char failed_with[CELLS * 16];
static int left;
static int hurt;

// A buffer is between two guards, before the first of which its size is kept, and holds rubbish until written.
void *array_allocate(int64_t size, int64_t align) {
    unsigned char *p = malloc((size_t)size + 3 * GUARD);

    (void)align;
    p = (unsigned char *)(((uintptr_t)p + GUARD - 1) & ~(uintptr_t)(GUARD - 1));
    memset(p, MARK, (size_t)size + 2 * GUARD);
    memcpy(p, &size, sizeof size);
    left++;
    return p + GUARD;
}

static void check(const unsigned char *p, int64_t from, int64_t to) {
    for (int64_t k = from; k < to; k++)
        if (p[k] != MARK) hurt = 1;
}

// Memory is not given back: a write to it afterwards, or a second release, is to be seen.
void array_release(void *at, int64_t size) {
    unsigned char *p = (unsigned char *)at - GUARD;
    int64_t had;

    memcpy(&had, p, sizeof had);

    if (had != size) hurt = 1;

    check(p, sizeof had, GUARD);
    check(p, GUARD + size, 2 * GUARD + size);
    had = -1;
    memcpy(p, &had, sizeof had);
    left--;
}

void array_fail(int64_t site, const void *operands, int64_t cells) {
    memcpy(failed_with, operands, (size_t)cells * 16);
    failed_at = site * CELLS + cells;
    longjmp(out, 1);
}

static void hex(const unsigned char *p, long n) {
    for (long k = 0; k < n; k++) printf("%02x", p[k]);
}

static int digit(int c) { return c <= '9' ? c - '0' : c - 'a' + 10; }

int main(void) {
    int f, n;

    while (scanf(" run %d %d", &f, &n) == 2) {
        _Alignas(16) static unsigned char args[CELLS * 16], results[CELLS * 16];
        static unsigned char *objects[CELLS];
        static long sizes[CELLS];

        memset(results, 0, sizeof results);

        for (int k = 0; k < n; k++) {
            char kind;
            uint64_t cell[2] = {0, 0};

            objects[k] = 0;

            if (scanf(" %c", &kind) != 1) return 2;

            if (kind == 'v') {
                if (scanf("%llx %llx", (unsigned long long *)&cell[0], (unsigned long long *)&cell[1]) != 2) return 2;
            } else if (kind == 'o') {
                if (scanf("%ld ", &sizes[k]) != 1) return 2;

                unsigned char *p = aligned_alloc(16, ((size_t)sizes[k] + 2 * GUARD + 15) & ~(size_t)15);

                memset(p, MARK, (size_t)sizes[k] + 2 * GUARD);

                for (long j = 0; j < sizes[k]; j++) {
                    int hi = getchar(), lo = getchar();

                    p[GUARD + j] = (unsigned char)(digit(hi) * 16 + digit(lo));
                }

                objects[k] = p + GUARD;
                cell[0] = (uint64_t)objects[k];
            } else {
                int of;
                long at;

                if (scanf("%d %ld", &of, &at) != 2) return 2;

                cell[0] = (uint64_t)(objects[of] + at);
            }

            memcpy(args + k * 16, cell, 16);
        }

        left = 0;
        hurt = 0;

        if (setjmp(out) == 0) {
            array_entries[f](args, results);
            printf("ret ");
            hex(results, array_results[f] * 16L);
        } else {
            printf("fail %ld ", failed_at / CELLS);
            hex(failed_with, failed_at % CELLS * 16);
        }

        for (int k = 0; k < n; k++)
            if (objects[k]) {
                check(objects[k] - GUARD, 0, GUARD);
                check(objects[k] - GUARD, GUARD + sizes[k], 2 * GUARD + sizes[k]);
            }

        printf(" left %d%s", left, hurt ? " hurt" : "");

        for (int k = 0; k < n; k++)
            if (objects[k]) {
                printf(" o ");
                hex(objects[k], sizes[k]);
                free(objects[k] - GUARD);
            }

        printf("\n");
        fflush(stdout);
    }

    return 0;
}
