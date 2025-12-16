#include "csr.h"

void pr_map(int worker_id,
            int NPROC,
            int iter_k,
            const char *csr_path, // e.g., "data/P_CSR.bin"
            const char *rank_iter_path, // e.g., "data/pi/rank_iter.bin"
            const char *tmp_dir) { // e.g., "data/tmp/"
    
    // Open CSR file (.bin)
    FILE *f_csr = fopen(csr_path, "rb");
    if (!f_csr) {
        perror("fopen csr path");
        exit(0);
    }

    // Read total number of rows into a temporary variable
    int32_t n = 0;
    fread(&n, sizeof(int32_t), 1, f_csr);
    fclose(f_csr);

    // Get the worker interval (Section 3.2.3.1)
    int32_t start = (worker_id * n) / NPROC;
    int32_t end = ((worker_id + 1) * n) / NPROC;
    
    // Populate local CSR object (Section 3.2.3.1.a)
    CSR csr;
    load_rows(csr_path, start, end, &csr);

    // Open PageRank vector (.bin)
    FILE *f_pi = fopen(rank_iter_path, "rb");
    if (!f_pi) {
        perror("fopen rank iter path");
        csr_free(&csr);
        exit(0);
    }

    // Load entries of pi_in (Sections 3.2.3.1.b,c)
    double *pi_in = malloc(n * sizeof(double));
    fread(pi_in, sizeof(double), n, f_pi);
    fclose(f_pi);

    // Allocate pi_partial (Section 3.2.3.1.d)
    // Initialize dangling (Section 3.2.3.1.e)
    double *pi_partial = calloc(n, sizeof(double));
    double local_dangling = 0.0;

    // Perform sparse multiplication (Section 3.2.3.1.f)
    ppi_step_partial(&csr, pi_in, start, end, pi_partial, &local_dangling);

    // Write pi_partial as data/tmp/map_k_W.bin (Section 3.2.3.1.g)
    char pi_path[512];
    snprintf(pi_path, sizeof(pi_path), "%s/map_%d_%d.bin", tmp_dir, iter_k, worker_id);

    FILE *f_partial = fopen(pi_path, "wb");
    if (!f_partial) {
        perror("fopen pi_path");
        exit(0);
    }

    fwrite(pi_partial, sizeof(double), n, f_partial);
    fclose(f_partial);

    // Write local_dangling as data/tmp/map_k_W_dangling.bin (Section 3.2.3.1.h)
    char ld_path[512];
    snprintf(ld_path, sizeof(ld_path), "%s/map_%d_%d_dangling.bin", tmp_dir, iter_k, worker_id);

    FILE *f_ld = fopen(ld_path, "wb");
    if (!f_ld) {
        perror("fopen ld_path");
        exit(0);
    }

    fwrite(&local_dangling, sizeof(double), 1, f_ld);
    fclose(f_ld);

    // Free CSR memory
    csr_free(&csr);

    // Free allotted memory
    free(pi_in);
    free(pi_partial);

    exit(0);
}