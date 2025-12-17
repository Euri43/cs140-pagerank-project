/******************************************************************************
 * pagerank_tester.c
 *
 * White-box tests for PageRank internal correctness.
 * Uses CSR + ppi_step_* to validate PageRank math.
 *
 * Exit code:
 *   0 = all tests passed
 *   1 = at least one test failed
 ******************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>

#include "csr.h"

#define EPS 1e-4
#define ALPHA 0.85

static int tests_passed = 0;
static int tests_failed = 0;

/* ============================================================================
 * Helpers
 * ============================================================================
 */

#define TEST_ASSERT(cond, msg)                                  \
    do {                                                        \
        if (!(cond)) {                                          \
            fprintf(stderr, "FAIL: %s\n", msg);                 \
            tests_failed++;                                     \
        } else {                                                \
            tests_passed++;                                     \
        }                                                       \
    } while (0)

#define ASSERT_NEAR(a, b, msg) \
    do { \
        if (fabs((a) - (b)) > EPS) { \
            fprintf(stderr, "FAIL: %s (Expected %f, Got %f)\n", msg, (double)(b), (double)(a)); \
            tests_failed++; \
        } else { \
            printf("   [PASS] %s\n", msg); \
            tests_passed++; \
        } \
    } while (0)

static int nearly_equal(double a, double b) {
    return fabs(a - b) < EPS;
}

static void write_struct_file(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) {
        perror("fopen");
        exit(1);
    }

    fprintf(f, "0|f0|[]|[f1,f2]\n");
    fprintf(f, "1|f1|[]|[f2]\n");
    fprintf(f, "2|f2|[]|[]\n");

    fclose(f);
}

/* ============================================================================
 * Single PageRank iteration using FULL SpMV
 * ============================================================================
 */

static void pagerank_step_full(
    const CSR *g,
    const double *pi_in,
    double *pi_out
) {
    double dangling = 0.0;

    /* zero output */
    for (int i = 0; i < g->n; i++) {
        pi_out[i] = 0.0;
    }

    ppi_step_full(g, pi_in, pi_out, &dangling);

    const double teleport = (1.0 - ALPHA) / g->n;
    const double dangling_term = ALPHA * dangling / g->n;

    for (int i = 0; i < g->n; i++) {
        pi_out[i] = ALPHA * pi_out[i] + teleport + dangling_term;
    }
}

/* ============================================================================
 * TEST 1: One-step PageRank correctness
 * ============================================================================
 */

static void test_single_iteration(void) {
    write_struct_file("STRUCT_pr.txt");

    csr_build_from_struct(
        "STRUCT_pr.txt",
        "P_CSR.bin",
        "nodes.bin"
    );

    CSR g = {0};
    load_full("P_CSR.bin", &g);

    double pi0[3] = {1.0 / 3, 1.0 / 3, 1.0 / 3};
    double pi1[3];

    pagerank_step_full(&g, pi0, pi1);

    TEST_ASSERT(nearly_equal(pi1[0], 0.144444), "PR iter1 pi[0]");
    TEST_ASSERT(nearly_equal(pi1[1], 0.286111), "PR iter1 pi[1]");
    TEST_ASSERT(nearly_equal(pi1[2], 0.569444), "PR iter1 pi[2]");

    csr_free(&g);
}

/* ============================================================================
 * TEST 2: Convergence behavior
 * ============================================================================
 */

static void test_convergence(void) {
    CSR g = {0};
    load_full("P_CSR.bin", &g);

    double pi_old[3] = {1.0 / 3, 1.0 / 3, 1.0 / 3};
    double pi_new[3];

    for (int iter = 0; iter < 100; iter++) {
        pagerank_step_full(&g, pi_old, pi_new);

        for (int i = 0; i < 3; i++) {
            pi_old[i] = pi_new[i];
        }
    }

    TEST_ASSERT(pi_new[2] > pi_new[1], "Sink (2) has higher rank than (1)");
    TEST_ASSERT(pi_new[1] > pi_new[0], "Node (1) has higher rank than source (0)");
    
    double sum = pi_new[0] + pi_new[1] + pi_new[2];
    ASSERT_NEAR(sum, 1.0, "Sum of ranks is 1.0");

    csr_free(&g);
}

/* ============================================================================
 * TEST 3: Partial vs full equivalence
 * ============================================================================
 */

static void test_partial_equivalence(void) {
    CSR g_full = {0};
    load_full("P_CSR.bin", &g_full);
    double pi_in[3]  = {1.0, 1.0, 1.0};
    double full[3]   = {0.0, 0.0, 0.0};
    double d1 = 0.0;
    ppi_step_full(&g_full, pi_in, full, &d1);
    csr_free(&g_full);

    double part[3] = {0.0, 0.0, 0.0};
    double d2 = 0.0;

    CSR g_part1 = {0};
    load_rows("P_CSR.bin", 0, 1, &g_part1);
    double d_tmp = 0;
    ppi_step_partial(&g_part1, pi_in, 0, 1, part, &d_tmp);
    d2 += d_tmp;
    csr_free(&g_part1);

    CSR g_part2 = {0};
    load_rows("P_CSR.bin", 1, 3, &g_part2);
    d_tmp = 0;
    ppi_step_partial(&g_part2, pi_in, 1, 3, part, &d_tmp);
    d2 += d_tmp;
    csr_free(&g_part2);

    ASSERT_NEAR(full[0], part[0], "partial == full [0]");
    ASSERT_NEAR(full[1], part[1], "partial == full [1]");
    ASSERT_NEAR(full[2], part[2], "partial == full [2]");
    ASSERT_NEAR(d1, d2, "dangling mass equal");
}

/* ============================================================================
 * Main
 * ============================================================================
 */

int main(void) {
    printf("Running PageRank internal tests...\n");

    test_single_iteration();
    test_convergence();
    test_partial_equivalence();

    printf("PageRank tests passed: %d\n", tests_passed);
    printf("PageRank tests failed: %d\n", tests_failed);

    return (tests_failed == 0) ? 0 : 1;
}
