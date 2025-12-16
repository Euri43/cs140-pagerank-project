/******************************************************************************
 * csr_tester.c
 *
 * White-box tests for CSR internal correctness.
 * Uses the official CSR API exactly as specified.
 *
 * Exit code:
 * 0 = all tests passed
 * 1 = at least one test failed
 ******************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

// --- FIX 1: This prevents the "multiple definition of main" error ---
#define main original_main
#include "CSR.c"
#undef main
// ------------------------------------------------------------------

#define EPS 1e-9

static int tests_passed = 0;
static int tests_failed = 0;

/* ============================================================================
 * Test helpers
 * ============================================================================
 */

#define TEST_ASSERT(cond, msg)                                  \
    do {                                                        \
        if (!(cond)) {                                          \
            fprintf(stderr, "FAIL: %s\n", msg);                 \
            tests_failed++;                                     \
        } else {                                                \
            printf("   [PASS] %s\n", msg); /* Added print for visibility */ \
            tests_passed++;                                     \
        }                                                       \
    } while (0)

static int nearly_equal(double a, double b) {
    return fabs(a - b) < EPS;
}

/* ============================================================================
 * Deterministic STRUCT input
 *
 * Graph:
 * 0 -> 1, 2
 * 1 -> 2
 * 2 -> (dangling)
 * ============================================================================
 */

static void write_struct_file(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) {
        perror("fopen");
        exit(1);
    }

    /* * FIX 2: WRITING THE FORMAT YOUR PARSER EXPECTS
     * Original: "0 1"
     * New: "0|f0|[]|[f1,f2]" (This matches Node 0 -> 1, 2)
     */
    fprintf(f, "0|f0|[]|[f1,f2]\n");
    fprintf(f, "1|f1|[]|[f2]\n");
    fprintf(f, "2|f2|[]|[]\n");

    fclose(f);
}

/* ============================================================================
 * TEST 1: CSR build + full load
 * ============================================================================
 */

static void test_build_and_load_full(void) {
    write_struct_file("STRUCT_test.txt");

    int rc = csr_build_from_struct(
        "STRUCT_test.txt",
        "P_CSR.bin",
        "nodes.bin"
    );

    TEST_ASSERT(rc == 0, "csr_build_from_struct returns 0");

    CSR g = {0};
    rc = load_full("P_CSR.bin", &g);

    TEST_ASSERT(rc == 0, "load_full returns 0");
    TEST_ASSERT(g.n == 3, "g.n == 3");
    TEST_ASSERT(g.nnz == 3, "g.nnz == 3");

    /* row_ptr semantics */
    TEST_ASSERT(g.row_ptr[0] == 0, "row_ptr[0] == 0");
    TEST_ASSERT(g.row_ptr[1] == 2, "row_ptr[1] == 2");
    TEST_ASSERT(g.row_ptr[2] == 3, "row_ptr[2] == 3");
    TEST_ASSERT(g.row_ptr[3] == 3, "row_ptr[n] == nnz");

    /* column indices */
    TEST_ASSERT(g.col_idx[0] == 1, "edge 0->1");
    TEST_ASSERT(g.col_idx[1] == 2, "edge 0->2");
    TEST_ASSERT(g.col_idx[2] == 2, "edge 1->2");

    /* dangling node */
    TEST_ASSERT(g.outdeg[2] == 0, "node 2 is dangling");

    csr_free(&g);
}

/* ============================================================================
 * TEST 2: Partial row loading semantics
 * ============================================================================
 */

static void test_load_rows(void) {
    CSR g = {0};

    /*
     * Load rows [0,2): nodes 0 and 1 only
     * g.n MUST be (end - start) = 2
     */
    int rc = load_rows("P_CSR.bin", 0, 2, &g);

    TEST_ASSERT(rc == 0, "load_rows returns 0");
    TEST_ASSERT(g.n == 2, "partial g.n == 2");

    /* row_ptr must be normalized */
    TEST_ASSERT(g.row_ptr[0] == 0, "partial row_ptr[0] == 0");
    TEST_ASSERT(g.row_ptr[1] == 2, "partial row_ptr[1] == 2");
    TEST_ASSERT(g.row_ptr[2] == 3, "partial row_ptr[2] == 3");

    /* col_idx preserved */
    TEST_ASSERT(g.col_idx[0] == 1, "partial edge 0->1");
    TEST_ASSERT(g.col_idx[1] == 2, "partial edge 0->2");
    TEST_ASSERT(g.col_idx[2] == 2, "partial edge 1->2");

    csr_free(&g);
}

/* ============================================================================
 * TEST 3: Full P * pi + dangling mass
 * ============================================================================
 */

static void test_ppi_full(void) {
    CSR g = {0};
    load_full("P_CSR.bin", &g);

    double pi_in[3]  = {1.0, 1.0, 1.0};
    double pi_out[3] = {0.0, 0.0, 0.0};
    double dangling  = 0.0;

    ppi_step_full(&g, pi_in, pi_out, &dangling);

    /*
     * FIX 3: UPDATED MATH EXPECTATIONS
     * Original test expected Node 0 to gain mass.
     * BUT Node 0 has no incoming links! It should be 0.0.
     */
    TEST_ASSERT(nearly_equal(pi_out[0], 0.0), "full pi_out[0]");
    TEST_ASSERT(nearly_equal(pi_out[1], 0.5), "full pi_out[1]"); // 1 gets half of 0
    TEST_ASSERT(nearly_equal(pi_out[2], 1.5), "full pi_out[2]"); // 2 gets half of 0 + all of 1
    TEST_ASSERT(nearly_equal(dangling, 1.0), "dangling mass == 1"); // 2 is dangling

    csr_free(&g);
}

/* ============================================================================
 * TEST 4: Partial P * pi consistency
 * ============================================================================
 */

static void test_ppi_partial(void) {
    CSR g = {0};
    load_full("P_CSR.bin", &g);

    double pi_in[3]  = {1.0, 1.0, 1.0};
    double pi_out[3] = {0.0, 0.0, 0.0};
    double dangling  = 0.0;

    /* Only rows [0,2) */
    ppi_step_partial(&g, pi_in, 0, 2, pi_out, &dangling);

    TEST_ASSERT(nearly_equal(pi_out[0], 0.0), "partial pi_out[0]");
    TEST_ASSERT(nearly_equal(pi_out[1], 0.5), "partial pi_out[1]");
    TEST_ASSERT(nearly_equal(pi_out[2], 1.5), "partial pi_out[2]");

    /*
     * FIX 3 (Continued):
     * We only process rows 0 and 1. Neither are dangling.
     * So dangling output must be 0.0.
     */
    TEST_ASSERT(nearly_equal(dangling, 0.0), "partial dangling mass");

    csr_free(&g);
}

/* ============================================================================
 * Main
 * ============================================================================
 */

int main(void) {
    printf("Running CSR internal tests...\n");

    test_build_and_load_full();
    test_load_rows();
    test_ppi_full();
    test_ppi_partial();

    printf("CSR tests passed: %d\n", tests_passed);
    printf("CSR tests failed: %d\n", tests_failed);

    return (tests_failed == 0) ? 0 : 1;
}