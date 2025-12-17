#include "csr.h"


// helper: filename -> node id
static int get_f_id(char **file_names, int n, const char *name) {
    for (int i = 0; i < n; i++) {
        if (file_names[i] && strcmp(file_names[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

int csr_build_from_struct(const char *struct_path,
                          const char *csr_out_path,
                          const char *nodes_out_path) {
    // open file
    FILE *f = fopen(struct_path, "r");
    if (!f) {return -1;}

    // inputs for getline 
    char *cur_line = NULL; size_t cap = 0; ssize_t len;
    // dynamic array for lines 
    char **lines = NULL; int n = 0, cap_lines = 0;
    // read line by line and store them in lines
    while ((len = getline(&cur_line, &cap, f)) != -1) {
        // removes newline
        if (len && cur_line[len - 1] == '\n') {cur_line[len - 1] = '\0';}
        // double check if n == # of files
        if (cur_line[0] == '\0') {continue;}
        // resizing of lines arr
        if (cap_lines == n) {
            if (cap_lines){
                cap_lines *= 2;
            } else {
                cap_lines = 8;
            }
            char **tmp_copy = realloc(lines, cap_lines * sizeof(char *));
            if (!tmp_copy) {fclose(f); free(cur_line);goto fail;}
            lines = tmp_copy;
        }
        lines[n++] = strdup(cur_line);
        if (!lines[n - 1]) {fclose(f); free(cur_line); goto fail;}
    }
    free(cur_line); fclose(f);

    // assign node ID to filenames
    char **file_names = calloc(n, sizeof(char *));
    if (!file_names) {goto fail;}
    for (int i = 0; i < n; i++) {
        char *cur_line = strdup(lines[i]);
        if (!cur_line) {goto fail;}

        // skip path
        strtok(cur_line, "|");                 
        // get the file name
        char *fname = strtok(NULL, "|");
        if (!fname) {free(cur_line); goto fail;}

        file_names[i] = strdup(fname);
        if (!file_names[i]) {free(cur_line); goto fail;}
        free(cur_line);
    }

    // get the outdegree and nnz 
    int32_t *outdeg = calloc(n, sizeof(int32_t)); int32_t nnz = 0;
    if (!outdeg) {goto fail;}

    for (int i = 0; i < n; i++) {
        char *cur_line = strdup(lines[i]);
        if (!cur_line) {goto fail;}

        // skip the path, filename, and inlinks
        strtok(cur_line, "|"); strtok(NULL, "|"); strtok(NULL, "|");

        // get the outlink  
        char *outlink = strtok(NULL, "|");
        if (!outlink) {free(cur_line); continue;}

        // count only if non-empty list
        if (outlink[0] == '[' && outlink[1] != ']') {
            // skip '['
            char *tmp_copy = strdup(outlink + 1);  
            if (!tmp_copy) {free(cur_line); goto fail;}
            // skip ']'
            char *end = strchr(tmp_copy, ']');
            if (end) {*end = '\0';}

            // counts the number of outdeg and nnz
            for (char *name = strtok(tmp_copy, ","); name; name = strtok(NULL, ",")) {
                while (*name == ' ') name++;
                int id = get_f_id(file_names, n, name);
                if (id >= 0) {outdeg[i]++; nnz++;}
            }
            free(tmp_copy);
        }
        free(cur_line);
    }

    // build *row_ptr (vector r)
    int32_t *row_ptr = malloc((n + 1) * sizeof(int32_t));
    if (!row_ptr) {goto fail;}

    row_ptr[0] = 0;
    for (int i = 0; i < n; i++){
        row_ptr[i + 1] = row_ptr[i] + outdeg[i];
    }
    
    // build *col_idx (vector c)
    int32_t *col_idx = malloc(nnz * sizeof(int32_t));
    if (!col_idx) {goto fail;}

    for (int i = 0; i < n; i++) {
        int start = row_ptr[i];  
        char *cur_line = strdup(lines[i]);
        if (!cur_line) {goto fail;}

        // skip the path, filename, and inlinks
        strtok(cur_line, "|"); strtok(NULL, "|"); strtok(NULL, "|");

        // get the outlink  
        char *outlink = strtok(NULL, "|");
        if (!outlink) {free(cur_line); continue;}

        // write only if non-empty list
        if (outlink[0] == '[' && outlink[1] != ']') {
            // skip '['
            char *tmp_copy = strdup(outlink + 1);  
            if (!tmp_copy) {free(cur_line); goto fail;}
            // skip ']'
            char *end = strchr(tmp_copy, ']');
            if (end) {*end = '\0';}

            // builds the col_idx
            for (char *name = strtok(tmp_copy, ","); name; name = strtok(NULL, ",")) {
                while (*name == ' ') name++;
                int id = get_f_id(file_names, n, name);
                if (id >= 0) {col_idx[start++] = id;}
            }
            free(tmp_copy);
        }
        free(cur_line);
    }

    // double check 
    for (int i = 0; i < n; i++) {
        if (row_ptr[i + 1] - row_ptr[i] != outdeg[i]) {
            fprintf(stderr, "Mismatch at node %d\n", i);
            goto fail;
        }
    }

    // write CSR to binary file
    FILE *output_f = fopen(csr_out_path, "wb");
    if (!output_f) {goto fail;}

    fwrite(&n, sizeof(int32_t), 1, output_f);
    fwrite(&nnz, sizeof(int32_t), 1, output_f);
    fwrite(row_ptr, sizeof(int32_t), n + 1, output_f);
    fwrite(col_idx, sizeof(int32_t), nnz, output_f);
    fwrite(outdeg, sizeof(int32_t), n, output_f);
    fclose(output_f);

    // Writing of nodes mapping
    FILE *nodes_f = fopen(nodes_out_path, "w");
    if (!nodes_f) {goto fail;}

    for (int i = 0; i < n; i++)
        fprintf(nodes_f, "%d %s\n", i, file_names[i]);
    fclose(nodes_f);

    for (int i = 0; i < n; i++) {
        free(lines[i]);
        free(file_names[i]);
    }
    free(lines);
    free(file_names);
    free(outdeg);
    free(row_ptr);
    free(col_idx);
    return 0;

    fail:
        if (lines) {
            for (int i = 0; i < n; i++) {
                free(lines[i]);
            }
        }
        free(lines);
        if (file_names) {
            for (int i = 0; i < n; i++) {
                free(file_names[i]);
            }
        }
        free(file_names);
        free(outdeg);
        free(row_ptr);
        free(col_idx);
        return -1;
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
    int32_t temp_n = 0, temp_nnz = 0;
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
    g_partial_out->outdeg = malloc(g_partial_out->n * sizeof(int32_t));
    fseek(f, (temp_n + temp_nnz + start_row + 3) * sizeof(int32_t), SEEK_SET);
    fread(g_partial_out->outdeg, sizeof(int32_t), g_partial_out->n, f);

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
    // Identify dangling nodes (Section 3.2.2)
    // Approach indicated by PageRank (Section 3.2.3.1.f)
    for (int j = 0; j < g->n; j ++) {
        if (dangling_out && g->outdeg[j] == 0) {
            *dangling_out += pi_in[j];
        }
        else {
            for (int k = g->row_ptr[j]; k < g->row_ptr[j + 1]; k ++) {
                int col = g->col_idx[k];
                pi_out[col] += pi_in[j] / g->outdeg[j];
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
    // Identify dangling nodes (Section 3.2.2)
    // Approach indicated by PageRank (Section 3.2.3.1.f)
    for (int i = start_row; i < end_row; i ++) {
        if (dangling_out && g->outdeg[i - start_row] == 0) {
            *dangling_out += pi_in[i];
        }
        else {
            for (int j = g->row_ptr[i - start_row]; j < g->row_ptr[i - start_row + 1]; j ++) {
                int col = g->col_idx[j];
                pi_out[col] += pi_in[i] / g->outdeg[i - start_row];
            }
        }
    }
}

#ifndef CSR_LIBRARY
int main(int argc, char **argv) {
    if (argc < 4) {
        return 1;
    }

    // Access the parameters
    const char *struct_path = argv[1];
    const char *csr_out_path = argv[2];
    const char *nodes_out_path = argv[3];

    // Build the CSR
    int result = csr_build_from_struct(struct_path, csr_out_path, nodes_out_path);

    if (result != 0) {
        fprintf(stderr, "Error: Failed to build CSR from %s\n", struct_path);
        return 1;
    }

    return 0;
}
#endif