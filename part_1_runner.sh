#!/bin/bash
set -e

# Configuration
MAX_FILES=3
MAX_DIRS=3
MAX_DEPTH=3

NUM_THREADS_START=1
NUM_THREADS_END=10

STRUCTURES=("forest" "connected" "full" "random")

OUTPUT_DIR="part-1-outputs"
MULTI_EXEC="./multithreaded"
FILES_GENERATOR="python3 files_generator.py"

mkdir -p "$OUTPUT_DIR"

# Main runner
for STRUCT in "${STRUCTURES[@]}"; do
    STRUCT_DIR="$OUTPUT_DIR/$STRUCT"
    mkdir -p "$STRUCT_DIR"

    echo "========================================"
    echo "Running structure: $STRUCT"
    echo "========================================"

    for T in $(seq $NUM_THREADS_START $NUM_THREADS_END); do
        echo "  -> Threads: $T"

        # Reinitialize files directory
        rm -rf files
        rm -f "STRUCT N file links.txt"

        $FILES_GENERATOR $MAX_FILES $MAX_DIRS $MAX_DEPTH "$STRUCT"

        LOG_FILE="$STRUCT_DIR/log_threads_${T}.txt"

        START=$(date +%s%N)
        $MULTI_EXEC "$T" "$STRUCT" >"$LOG_FILE" 2>&1
        END=$(date +%s%N)

        DURATION_MS=$(( (END - START) / 1000000 ))
        echo "Duration: ${DURATION_MS} ms" >>"$LOG_FILE"

        # Save output file for this run
        cp "STRUCT N file links.txt" "$STRUCT_DIR/STRUCT_threads_${T}.txt"
    done
done

echo "All runs completed successfully."
