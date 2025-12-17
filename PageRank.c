#include "csr.h"
#include <sys/wait.h>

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

void pr_reduce(int reducer_id,
               int NPROC,
               int iter_k,
               int32_t n_total,
               double alpha,
               const char *tmp_dir,
               const char *rank_out_dir) {
    // Determine the interval [start_idx, end_idx) (Section 3.2.3.2.a)
    int32_t start = (reducer_id * n_total) / NPROC;
    int32_t end   = ((reducer_id + 1) * n_total) / NPROC;
    int32_t L     = end - start;

    // Allocate and initialize link_sum array (Section 3.2.3.2.b)
    double *link_sum = calloc(L, sizeof(double));
    if (!link_sum) {exit(1);}

    // Initialize total_dangling (Section 3.2.3.2.c)
    double total_dangling = 0.0;

    // (Section 3.2.3.2.d)
    for (int W = 0; W < NPROC; W++) {
        char path[512];

        // Open corresponding intermediate file (Section 3.2.3.2.d.i)
        snprintf(path, sizeof(path),"%s/map_%d_%d.bin", tmp_dir, iter_k, W);
        FILE *f = fopen(path, "rb");
        if (!f) {exit(1);}
        double *pi_partial = malloc(n_total * sizeof(double));
        // reads its full pi_partial
        fread(pi_partial, sizeof(double), n_total, f);

        // Close map partial file (Section 3.2.3.2.d.iii)
        fclose(f);  

        // Accumulate partial PageRank values for local slice (Section 3.2.3.2.d.ii)
        for (int32_t j = start; j < end; j++) {
            link_sum[j - start] += pi_partial[j];
        }
        free(pi_partial);

        // Open map worker dangling mass file (Section 3.2.3.2.d.iv)
        snprintf(path, sizeof(path), "%s/map_%d_%d_dangling.bin", tmp_dir, iter_k, W);
        f = fopen(path, "rb");
        if (!f) {exit(1);}
        double d = 0.0;
        fread(&d, sizeof(double), 1, f);
        fclose(f);

        // add to the total dangling (Section 3.2.3.2.d.iv)
        total_dangling += d;
    }

    // Compute random jump and dangling parts (Section 3.2.3.2.f)
    double random_part   = alpha / n_total;
    double dangling_part = (1.0 - alpha) * total_dangling / n_total;

    // Open output file for reducer worker (Section 3.2.3.2.g)
    char out_path[512];
    snprintf(out_path, sizeof(out_path), "%s/rank_iter_%d_%d.bin", rank_out_dir, iter_k + 1, reducer_id);

    FILE *out = fopen(out_path, "wb");
    if (!out) {exit(1);}

    // Compute and write final PageRank values for this slice (Section 3.2.3.2.h)
    for (int32_t t = 0; t < L; t++) {
        double val = random_part + dangling_part + (1.0 - alpha) * link_sum[t];
        fwrite(&val, sizeof(double), 1, out);
    }

    // Close output file  (Section 3.2.3.2.i)
    fclose(out);
    free(link_sum);
    exit(0);
}

void pr_master(const char *csr_path,
               int NPROC,
               int num_iters,
               double alpha,
               const char *tmp_dir,
               const char *rank_out_dir) {
    
    // Create the file directories
    char run[512];
    sprintf(run, "mkdir -p %s", tmp_dir);
    system(run);

    sprintf(run, "mkdir -p %s", rank_out_dir);
    system(run);
    
    // get total number of files 
    FILE *f = fopen(csr_path, "rb");
    if (!f) { perror("fopen csr path"); exit(1);}
    int32_t n_total;
    fread(&n_total, sizeof(int32_t), 1, f);
    fclose(f);

    char final_path[512];
    snprintf(final_path, sizeof(final_path), "%s/rank_iter.bin", rank_out_dir);

    double *vec = malloc(n_total * sizeof(double));
    for (int i = 0; i < n_total; i ++) {
        vec[i] = 1.0 / n_total;
    }

    FILE *fvec = fopen(final_path, "wb");
    fwrite(vec, sizeof(double), n_total, fvec);
    fclose(fvec);
    free(vec);

    for (int iter = 0; iter < num_iters; iter++) {
        // pr_map
        for (int w = 0; w < NPROC; w++) {
            pid_t pid = fork();
            if (pid == 0) {
                pr_map(w, NPROC, iter, csr_path, final_path, tmp_dir); 
            }
        }
        // Wait for all map workers
        for (int w = 0; w < NPROC; w++) {
            wait(NULL);
        }

        // pr_reduce
        for (int r = 0; r < NPROC; r++) {
            pid_t pid = fork();
            if (pid == 0) {
                pr_reduce(r, NPROC, iter, n_total, alpha, tmp_dir, rank_out_dir);
            }
        }

        // Wait for all reduce workers 
        for (int rw = 0; rw < NPROC; rw++) {
            wait(NULL);
        }

        FILE *final = fopen(final_path, "wb");
        if (!final) {exit(1);}
        for (int rid = 0; rid < NPROC; rid++) {
            char part_file[512];
            snprintf(part_file, sizeof(part_file), "%s/rank_iter_%d_%d.bin", rank_out_dir, iter + 1, rid);
            FILE *part = fopen(part_file, "rb");
            if (!part) {exit(1);}
            double val;
            while (fread(&val, sizeof(double), 1, part) == 1) {
                fwrite(&val, sizeof(double), 1, final);
            }
            fclose(part);
        }
        fclose(final);
    }

    // Print the final iteration representing the PageRank (Section 3.2.4.2)
    FILE *rankings = fopen(final_path, "rb");
    if (rankings) {
        double res;
        while (fread(&res, sizeof(double), 1, rankings) == 1) {
            printf("%.10f\n", res);
        }
        fclose(rankings);
    }
}

#ifndef PAGERANK_LIBRARY
int main(int argc, char **argv) {
    if (argc < 2) {
        return 1;
    }

    // For SearchEngine
    if (argc == 5 && strcmp(argv[1], "map") != 0 && strcmp(argv[1], "reduce") != 0 && strcmp(argv[1], "run") != 0) {
        pr_master(argv[1], atoi(argv[2]), atoi(argv[3]), atof(argv[4]), "data/tmp", "data/pi");
        return 0;
    }

    // Command: ./pagerank map <nproc> <iter> <csr> <pi_in> <tmp>
    if (strcmp(argv[1], "map") == 0) {
        if (argc < 7) {fprintf(stderr, "Missing arguments for map\n"); return 1;}
        
        int nproc = atoi(argv[2]);
        int iter_k = atoi(argv[3]);
        char *csr_path = argv[4];
        char *rank_iter_path = argv[5];
        char *tmp_dir = argv[6];

        for (int w = 0; w < nproc; w++) {
            pr_map(w, nproc, iter_k, csr_path, rank_iter_path, tmp_dir);
        }
        return 0;
    }

    // Command: ./pagerank reduce <nproc> <iter> <n> <alpha> <tmp> <out_dir>
    if (strcmp(argv[1], "reduce") == 0) {
        if (argc < 8) {fprintf(stderr, "Missing arguments for reduce\n"); return 1;}

        int nproc = atoi(argv[2]);
        int iter_k = atoi(argv[3]);
        int n_total = atoi(argv[4]);
        double alpha = atof(argv[5]);
        char *tmp_dir = argv[6];
        char *rank_out_dir = argv[7];

        pr_reduce(0, nproc, iter_k, n_total, alpha, tmp_dir, rank_out_dir);
        return 0;
    }

    // Command: ./pagerank run <csr> <nproc> <iters> <alpha> <tmp> <rank_out_dir>
    if (strcmp(argv[1], "run") == 0) {
        if (argc < 8) {fprintf(stderr, "Missing arguments for run\n"); return 1;}

        char *csr_path = argv[2];
        int nproc = atoi(argv[3]);
        int max_iters = atoi(argv[4]);
        double alpha = atof(argv[5]);
        char *tmp_dir = argv[6];
        char *rank_out_dir = argv[7];

        pr_master(csr_path, nproc, max_iters, alpha, tmp_dir, rank_out_dir);
        return 0;
    }

    fprintf(stderr, "Unknown command: %s\n", argv[1]);
    return 1;
}
#endif
