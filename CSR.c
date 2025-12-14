#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    int32_t n; // number of files (rows)
    int32_t nnz; // number of non-zero edges
    int32_t *row_ptr; // length n+1, from vector r
    int32_t *col_idx; // length nnz, from vector c
    int32_t *outdeg; // length n, not the v vector; see next part
} CSR;

// Build CSR from Part 1 output, and write graph + nodes files.
int csr_build_from_struct(const char *struct_path,
                        const char *csr_out_path,
                        const char *nodes_out_path) {
    
}

// Load the entire CSR from P_CSR.bin into memory.
int load_full(const char *csr_path, CSR *g_out) {

}

// Load CSR from P_CSR.bin into memory.
int load_rows(const char *csr_path,
            int32_t start_row,
            int32_t end_row,
            CSR *g_partial_out) {
    
}
// NOTE: g_partial_out is a self-contained CSR.
// This means that "n" is (end_row - start_row), i.e.,
// row_ptr[0] = 0 to prevent segmentation faults.

// Free CSR heap allocations.
void csr_free(CSR *g) {

}

// Full P * pi (all rows), also returns dangling mass.
void ppi_step_full(const CSR *g,
                const double *pi_in, // length g->n
                double *pi_out, // length g->n (must be zeroed)
                double *dangling_out) { // may be NULL
    
} 
                
// Partial P * pi for rows [start_row, end_row)
void ppi_step_partial(const CSR *g,
                    const double *pi_in, // length g->n
                    int32_t start_row, // inclusive
                    int32_t end_row, // exclusive
                    double *pi_out, // length g->n, ADDITIVE
                    double *dangling_out) { // may be NULL
    
}