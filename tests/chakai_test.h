/*
 * Tiny self-contained test helper for Chakai (no external framework).
 *
 * A test file defines cases with TEST(name) { ... } and lists them in main():
 *
 *     int main(int argc, char **argv)
 *     {
 *         static const ct_case cases[] = { CT_CASE(first), CT_CASE(second) };
 *         return ct_main("test_x", cases, sizeof cases / sizeof cases[0], argc, argv);
 *     }
 *
 * With no argument every case runs; with a case name only that one runs (CMake
 * registers each TEST() of a file as its own CTest test, by scanning the source).
 * A case fails if any CT_CHECK* in it fails; later cases still run.
 */
#ifndef CHAKAI_TEST_H
#define CHAKAI_TEST_H

#include <stdio.h>
#include <string.h>

typedef struct {
    const char *name;
    void (*fn)(void);
} ct_case;

static int ct_case_failures = 0; /* failed checks in the running case */

#define TEST(name) static void name(void)
#define CT_CASE(name) { #name, name }

#define CT_CHECK(cond) \
    do { \
        if (!(cond)) { \
            ct_case_failures++; \
            fprintf(stderr, "%s:%d: CHECK FAILED: %s\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)

#define CT_CHECK_EQ(actual, expected) \
    do { \
        long long ct_a = (long long)(actual); \
        long long ct_e = (long long)(expected); \
        if (ct_a != ct_e) { \
            ct_case_failures++; \
            fprintf(stderr, "%s:%d: CHECK FAILED: %s == %s (got %lld, expected %lld)\n", \
                    __FILE__, __LINE__, #actual, #expected, ct_a, ct_e); \
        } \
    } while (0)

#define CT_CHECK_STR(actual, expected) \
    do { \
        const char *ct_sa = (actual); \
        const char *ct_se = (expected); \
        if (ct_sa == NULL || strcmp(ct_sa, ct_se) != 0) { \
            ct_case_failures++; \
            fprintf(stderr, "%s:%d: CHECK FAILED: %s == \"%s\" (got \"%s\")\n", \
                    __FILE__, __LINE__, #actual, ct_se, ct_sa != NULL ? ct_sa : "(null)"); \
        } \
    } while (0)

static inline int ct_run_case(const ct_case *c)
{
    ct_case_failures = 0;
    c->fn();
    if (ct_case_failures != 0) {
        printf("[FAIL] %s (%d failed checks)\n", c->name, ct_case_failures);
        return 1;
    }
    printf("[ OK ] %s\n", c->name);
    return 0;
}

static inline int ct_main(const char *suite, const ct_case *cases, size_t n, int argc, char **argv)
{
    size_t i;
    int failed = 0;

    if (argc > 1) {
        for (i = 0; i < n; i++) {
            if (strcmp(cases[i].name, argv[1]) == 0) {
                return ct_run_case(&cases[i]);
            }
        }
        fprintf(stderr, "%s: unknown test case \"%s\" (not listed in main?)\n", suite, argv[1]);
        return 2;
    }
    for (i = 0; i < n; i++) {
        failed += ct_run_case(&cases[i]);
    }
    printf("%s: %d of %d cases failed\n", suite, failed, (int)n);
    return failed != 0;
}

#endif /* CHAKAI_TEST_H */
