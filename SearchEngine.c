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

    char *txt_link = argv[1];
    int NPROC = atoi(argv[2]);
    int MAX_ITERS = atoi(argv[3]);
    double alpha = atof(argv[4]);

    char *cmd = NULL;
    size_t len_cmd = 0;

    char *file = NULL;
    size_t len_file = 0;
    int csr = 0;

    while (1) {
        // Accept command from user
        printf("Run Command: ");
        getline(&cmd, &len_cmd, stdin);
        cmd[strcspn(cmd, "\n")] = 0;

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

            // TODO: CSR on file

            // CSR is available from PAGERANK SETUP
            csr = 1;
        }
    }

    free(cmd);
    return 0;
}