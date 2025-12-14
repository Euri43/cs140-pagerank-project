#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc < 5) {
        fprintf(stderr, "Usage: %s <STRUCT_N_file_links.txt> <NPROC> <MAX_ITERS> <alpha> [DEBUG]\n",
                argv[0]);
        return 1;
    }

    // DEBUG switch
    int DEBUG = 0;
    if (argc > 5 && strcmp(argv[5], "TRUE") == 0) {
        DEBUG = 1;
    }

    // Initial variables
    char *txt_link = argv[1];
    int NPROC = atoi(argv[2]);
    int MAX_ITERS = atoi(argv[3]);
    double alpha = atof(argv[4]);

    // Debug #1
    if (DEBUG) {
        printf(".txt File: %s\n", txt_link);
        printf("NPROC: %d\n", NPROC);
        printf("MAX_ITERS: %d\n", MAX_ITERS);
        printf("alpha: %f\n", alpha);
    }

    // User command variables
    char *cmd = NULL;
    size_t len_cmd = 0;

    // CSR variables (in PAGERANK SETUP)
    char *file = NULL;
    size_t len_file = 0;
    int csr = 0;

    while (1) {
        // Accept command from user
        printf("Run Command: ");
        getline(&cmd, &len_cmd, stdin);
        cmd[strcspn(cmd, "\n")] = 0;

        // Debug #2
        if (DEBUG) {
            printf("User command: %s\n", cmd);
        }

        // cmd: QUIT, exit the program
        if (strcmp(cmd, "QUIT") == 0) {
            break;
        }

        // cmd: PAGERANK SETUP, create a CSR
        else if (strcmp(cmd, "PAGERANK SETUP") == 0) {
            // Accept STRUCT_N_file_links.txt from user
            printf("Filename (.txt): ");
            getline(&file, &len_file, stdin);
            file[strcspn(file, "\n")] = 0;

            // Debug #3
            if (DEBUG) {
                printf("CSR input file: %s\n", file);
            }

            // TODO: CSR on file

            // CSR is available from PAGERANK SETUP
            csr = 1;
        }
    }

    free(cmd);
    return 0;
}