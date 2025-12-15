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
    // Open file
    FILE *f = fopen(csr_path, "rb");
    if (!f) {
        perror("fopen csr path");
        return -1;
    }

    // Read number of rows and columns into g_out
    fread(&g_out->n, sizeof(int32_t), 1, f);
    fread(&g_out->nnz, sizeof(int32_t), 1, f);

    // Allocate rows, columns, and outlinks
    g_out->row_ptr = malloc((g_out->n + 1) * sizeof(int32_t));
    g_out->col_idx = malloc(g_out->nnz * sizeof(int32_t));
    g_out->outdeg = malloc(g_out->n * sizeof(int32_t));

    // Read rows, columns, and outlinks into g_out
    fread(g_out->row_ptr, sizeof(int32_t), g_out->n + 1, f);
    fread(g_out->col_idx, sizeof(int32_t), g_out->nnz, f);
    fread(g_out->outdeg, sizeof(int32_t), g_out->n, f);

    // End of function; close file
    fclose(f);
    return 0;
}

// Load CSR from P_CSR.bin into memory.
int load_rows(const char *csr_path,
            int32_t start_row,
            int32_t end_row,
            CSR *g_partial_out) {
    
    // Open file
    FILE *f = fopen(csr_path, "rb");
    if (!f) {
        perror("fopen csr path");
        return -1;
    }

    // Read total number of rows and columns into temporary variables
    int32_t temp_n = 0;
    int32_t temp_nnz = 0;
    fread(&temp_n, sizeof(int32_t), 1, f);
    fread(&temp_nnz, sizeof(int32_t), 1, f);

    // Read full row to determine start/end
    int32_t *row = malloc((temp_n + 1) * sizeof(int32_t));
    fread(row, sizeof(int32_t), temp_n + 1, f);

    // Get partial number of rows and columns
    g_partial_out->n = end_row - start_row;
    g_partial_out->nnz = row[end_row] - row[start_row];

    // Allocate rows and columns
    g_partial_out->row_ptr = malloc((g_partial_out->n + 1) * sizeof(int32_t));
    g_partial_out->col_idx = malloc(g_partial_out->nnz * sizeof(int32_t));

    // Adjust row indexing to prevent segmentation faults
    for (int i = 0; i < g_partial_out->n + 1; i ++) {
        g_partial_out->row_ptr[i] = row[start_row + i] - row[start_row];
    }

    // Read columns into g_partial_out, offset skipping rows before slice
    fseek(f, (temp_n + row[start_row] + 3) * sizeof(int32_t), SEEK_SET);
    fread(g_partial_out->col_idx, sizeof(int32_t), g_partial_out->nnz, f);

    // Read outlinks into g_partial_out, offset skipping past col_idx entries
    g_partial_out->outdeg = malloc(temp_n * sizeof(int32_t));
    fseek(f, (temp_n + temp_nnz + 3) * sizeof(int32_t), SEEK_SET);
    fread(g_partial_out->outdeg, sizeof(int32_t), temp_n, f);

    // End of function; free memory + close file
    free(row);
    fclose(f);
    return 0;
}
// NOTE: g_partial_out is a self-contained CSR.
// This means that "n" is (end_row - start_row), i.e.,
// row_ptr[0] = 0 to prevent segmentation faults.

// Free CSR heap allocations.
void csr_free(CSR *g) {
    // CSR doesn't exist
    if (!g) {
        return;
    }

    // Free pointer allocations
    free(g->row_ptr);
    free(g->col_idx);
    free(g->outdeg);

    // Reset pointers to NULL
    g->row_ptr = NULL;
    g->col_idx = NULL;
    g->outdeg = NULL;
}

// Full P * pi (all rows), also returns dangling mass.
void ppi_step_full(const CSR *g,
                const double *pi_in, // length g->n
                double *pi_out, // length g->n (must be zeroed)
                double *dangling_out) { // may be NULL

    // Zero pi_out to avoid complications from accumulation
    for (int i = 0; i < g->n; i ++) {
        pi_out[i] = 0.0;
    }

    // Zero dangling_out, if it's not NULL
    if (dangling_out) {
        *dangling_out = 0.0;
    }

    // Perform the CSR equation (Section 2.4)
    for (int j = 0; j < g->n; j ++) {
        for (int k = g->row_ptr[j]; k < g->row_ptr[j + 1]; k ++) {
            int col = g->col_idx[k];
            pi_out[j] += pi_in[col] / g->outdeg[col];
        }
    }

    // Identify dangling nodes (Section 3.2.2)
    if (dangling_out) {
        for (int m = 0; m < g->n; m ++) {
            if(g->outdeg[m] == 0) {
                *dangling_out += pi_in[m];
            }
        }
    }
} 
                
// Partial P * pi for rows [start_row, end_row)
void ppi_step_partial(const CSR *g,
                    const double *pi_in, // length g->n
                    int32_t start_row, // inclusive
                    int32_t end_row, // exclusive
                    double *pi_out, // length g->n, ADDITIVE
                    double *dangling_out) { // may be NULL

    // Zero dangling_out, if it's not NULL
    if (dangling_out) {
        *dangling_out = 0.0;
    }

    // Perform the CSR equation (Section 2.4) on [start_row, end_row)
    for (int i = start_row; i < end_row; i ++) {
        for (int j = g->row_ptr[i]; j < g->row_ptr[i + 1]; j ++) {
            int col = g->col_idx[j];
            pi_out[i] += pi_in[col] / g->outdeg[col];
        }
    }

    // Identify dangling nodes (Section 3.2.2)
    if (dangling_out) {
        for (int m = 0; m < g->n; m ++) {
            if(g->outdeg[m] == 0) {
                *dangling_out += pi_in[m];
            }
        }
    }
}