#!/bin/bash

# Config
MAX_FILES=3
MAX_DIRS=3
MAX_DEPTH=3
NUM_THREADS_START=1
NUM_THREADS_END=10
STRUCTURES=("forest" "connected" "full" "random")

OUTPUT_DIR="part-1-outputs"
MULTI_EXEC="./multithreaded"
FILES_GENERATOR="python3 ../files_generator.py"

mkdir -p "$OUTPUT_DIR"

for STRUCT in "${STRUCTURES[@]}"; do
    STRUCT_DIR="$OUTPUT_DIR/$STRUCT"
    mkdir -p "$STRUCT_DIR"
    
    # Generate files directory for this structure
    $FILES_GENERATOR $MAX_FILES $MAX_DIRS $MAX_DEPTH $STRUCT
    
    for T in $(seq $NUM_THREADS_START $NUM_THREADS_END); do
        LOG_FILE="$STRUCT_DIR/log_threads_$T.txt"
        
        echo "Running $MULTI_EXEC with $T threads on $STRUCT structure..."
        START=$(date +%s%N)
        
        $MULTI_EXEC $T >"$LOG_FILE" 2>&1
        
        END=$(date +%s%N)
        DURATION=$(( (END - START)/1000000 ))  # ms
        echo "Duration: $DURATION ms" >>"$LOG_FILE"
        
        # Copy STRUCT N file links.txt to output folder
        cp "STRUCT N file links.txt" "$STRUCT_DIR/STRUCT_threads_${T}.txt"
    done
done
