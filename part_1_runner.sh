#!/bin/bash
set -e

# Configuration
MAX_FILES=10
MAX_DIRS=5
MAX_DEPTH=5
SEED=123456789  # Fixed seed for reproducibility

NUM_THREADS_START=1
NUM_THREADS_END=10

STRUCTURES=("forest" "connected" "full" "random")

OUTPUT_DIR="part-1-outputs"
MULTI_EXEC="./multithreaded"
FILES_GENERATOR="python3 files_generator.py"

mkdir -p "$OUTPUT_DIR"

# Sanity check single-thread run
SANITY_STRUCT="TEST_1"
rm -rf files
$FILES_GENERATOR $MAX_FILES $MAX_DIRS $MAX_DEPTH "$SANITY_STRUCT" $SEED
$MULTI_EXEC 1 "$SANITY_STRUCT"

# Copy TEST_1 output to outputs folder
mkdir -p "$OUTPUT_DIR/$SANITY_STRUCT"
OUTPUT_FILE="${SANITY_STRUCT}_1_file_links.txt"
if [[ -f "$OUTPUT_FILE" ]]; then
    mv "$OUTPUT_FILE" "$OUTPUT_DIR/$OUTPUT_FILE"
fi

# Remove the empty TEST_1 folder if it was created
rmdir "$OUTPUT_DIR/$SANITY_STRUCT" 2>/dev/null || true

# Main runner for all structures
for STRUCT in "${STRUCTURES[@]}"; do
    STRUCT_DIR="$OUTPUT_DIR/$STRUCT"
    mkdir -p "$STRUCT_DIR"

    echo "========================================"
    echo "Running structure: $STRUCT"
    echo "========================================"

    for T in $(seq $NUM_THREADS_START $NUM_THREADS_END); do
        echo "  -> Threads: $T"

        # Clean previous files directory
        rm -rf files

        # Generate new files directory with fixed seed
        $FILES_GENERATOR $MAX_FILES $MAX_DIRS $MAX_DEPTH "$STRUCT" $SEED

        # Expected output file name
        OUTPUT_FILE="${STRUCT}_${T}_file_links.txt"

        # Remove any leftover files
        rm -f "$OUTPUT_FILE"

        # Run multithreaded grep
        LOG_FILE="$STRUCT_DIR/log_${STRUCT}_${T}.txt"
        START=$(date +%s%N)
        $MULTI_EXEC "$T" "$STRUCT" >"$LOG_FILE" 2>&1
        END=$(date +%s%N)

        # Duration in milliseconds
        DURATION_MS=$(( (END - START) / 1000000 ))
        echo "Duration: ${DURATION_MS} ms" | tee -a "$LOG_FILE"

        # Move the output file into the structured folder
        if [[ -f "$OUTPUT_FILE" ]]; then
            mv "$OUTPUT_FILE" "$STRUCT_DIR/$OUTPUT_FILE"
        else
            echo "ERROR: Expected output file '$OUTPUT_FILE' not found!" | tee -a "$LOG_FILE"
            exit 1
        fi
    done
done

echo "All runs completed successfully."
