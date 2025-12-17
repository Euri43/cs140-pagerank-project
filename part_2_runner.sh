#!/bin/bash
set -e

# Configuration
MAX_ITERS=100
ALPHA=0.15

NPROCS_START=1
NPROCS_END=8

STRUCTURES=("forest" "connected" "full" "random")

PART1_OUTPUT_DIR="part-1-outputs"
OUTPUT_DIR="part-2-outputs"

CSR_EXEC="./CSR"
PR_EXEC="./PageRank"

mkdir -p "$OUTPUT_DIR"

# Compile necessary files
gcc -o CSR CSR.c
gcc -o PageRank PageRank.c CSR.c -lm -DCSR_LIBRARY
mkdir -p "data"

for STRUCT in "${STRUCTURES[@]}"; do
    STRUCT_DIR="$OUTPUT_DIR/$STRUCT"
    mkdir -p "$STRUCT_DIR"

    echo "========================================"
    echo "Running structure: $STRUCT"
    echo "========================================"

    # Load links from Part 1 output
    LINKS_FILE="$PART1_OUTPUT_DIR/$STRUCT/${STRUCT}_1_file_links.txt"

    if [[ ! -f "$LINKS_FILE" ]]; then
        echo "ERROR: Required input '$LINKS_FILE' not found!"
        exit 1
    fi

    # Copy links file into part-2-outputs
    cp "$LINKS_FILE" "$STRUCT_DIR/"

    # Create CSR from links file
    CSR_PATH="data/graph.csr"
    NODES_PATH="data/nodes.txt"

    $CSR_EXEC "$LINKS_FILE" "$CSR_PATH" "$NODES_PATH"

    # Run PageRank
    for N in $(seq $NPROCS_START $NPROCS_END); do
        echo "NPROC: $N"

        LOG_FILE="$STRUCT_DIR/log_${STRUCT}_${N}.txt"
        START=$(date +%s%N)
        $PR_EXEC "$CSR_PATH" "$N" "$MAX_ITERS" "$ALPHA" > "$LOG_FILE" 2>&1
        END=$(date +%s%N)

        DURATION_MS=$(((END - START) / 1000000))
        echo "Duration: ${DURATION_MS} ms" | tee -a "$LOG_FILE"

        echo "" >> "$LOG_FILE"
    done
done

echo "All PageRank runs completed successfully."