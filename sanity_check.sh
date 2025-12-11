#!/bin/bash

VERBOSE=0
SKIP_VALGRIND=0
QUICK_MODE=0
TEST_PASSED=0
TEST_FAILED=0
TEST_TOTAL=0

# Color codes
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
MAGENTA='\033[0;35m'
CYAN='\033[0;36m'
BOLD='\033[1m'
NC='\033[0m' # No Color

# Test directories
TEST_DIR="test_sanity"
FILES_DIR="files"
BACKUP_DIR="files_backup"

# Executables
MULTITHREADED_EXEC="./multithreaded"
FILES_GENERATOR="python3 files_generator.py" 
# Valgrind settings
VALGRIND_OPTS="--leak-check=full --show-leak-kinds=all --track-origins=yes --error-exitcode=1"

print_header() {
    echo -e "${BOLD}${BLUE}"
    echo "============================================================================="
    echo "$1"
    echo "============================================================================="
    echo -e "${NC}"
}

print_section() {
    echo -e "${BOLD}${CYAN}--- $1 ---${NC}"
}

print_success() {
    echo -e "${GREEN}✓ PASS${NC}: $1"
    ((TEST_PASSED++))
    ((TEST_TOTAL++))
}

print_fail() {
    echo -e "${RED}✗ FAIL${NC}: $1"
    ((TEST_FAILED++))
    ((TEST_TOTAL++))
}

print_warning() {
    echo -e "${YELLOW}⚠ WARNING${NC}: $1"
}

print_info() {
    echo -e "${BLUE}ℹ INFO${NC}: $1"
}

verbose_echo() {
    if [ $VERBOSE -eq 1 ]; then
        echo -e "${MAGENTA}[VERBOSE]${NC} $1"
    fi
}

parse_args() {
    while [[ $# -gt 0 ]]; do
        case $1 in
            --verbose)
                VERBOSE=1
                shift
                ;;
            --skip-valgrind)
                SKIP_VALGRIND=1
                shift
                ;;
            --quick)
                QUICK_MODE=1
                shift
                ;;
            --help)
                print_header "Help - Sanity Check Script"
                echo "Usage: ./sanity_check.sh [OPTIONS]"
                echo ""
                echo "Options:"
                echo "  --verbose         Enable verbose output"
                echo "  --skip-valgrind   Skip Valgrind memory leak tests"
                echo "  --quick          Run only essential tests"
                echo "  --help           Show this help message"
                exit 0
                ;;
            *)
                echo "Unknown option: $1"
                echo "Use --help for usage information"
                exit 1
                ;;
        esac
    done
}

cleanup() {
    verbose_echo "Cleaning up test artifacts..."
    rm -rf "$TEST_DIR" 2>/dev/null
    rm -f *_file_links.txt 2>/dev/null
    rm -f core.* 2>/dev/null
}

setup() {
    print_section "Setting Up Test Environment"
    
    # Create test directory
    mkdir -p "$TEST_DIR"
    cd "$TEST_DIR" || exit 1
    
    # Backup existing files directory if it exists
    if [ -d "../$FILES_DIR" ]; then
        verbose_echo "Backing up existing files directory..."
        cp -r "../$FILES_DIR" "../$BACKUP_DIR"
    fi
    
    print_info "Test environment ready"
}

# Restore environment
teardown() {
    print_section "Tearing Down Test Environment"
    
    cd ..
    
    # Restore backup if it exists
    if [ -d "$BACKUP_DIR" ]; then
        verbose_echo "Restoring original files directory..."
        rm -rf "$FILES_DIR"
        mv "$BACKUP_DIR" "$FILES_DIR"
    fi
    
    # Cleanup test directory
    rm -rf "$TEST_DIR"
    
    print_info "Environment restored"
}

# Test 1: Compilation Tests
test_compilation() {
    print_header "TEST SUITE 1: COMPILATION CHECKS"
    
    # Test 1.1: Check if source file exists
    print_section "Test 1.1: Source File Existence"
    if [ -f "multithreaded.c" ]; then
        print_success "multithreaded.c exists"
    else
        print_fail "multithreaded.c not found"
        return 1
    fi
    
    # Test 1.2: Compile with standard flags
    print_section "Test 1.2: Standard Compilation"
    if gcc -o multithreaded multithreaded.c -pthread -Wall -Wextra 2>compile_errors.txt; then
        print_success "Compilation successful with -Wall -Wextra"
    else
        print_fail "Compilation failed"
        cat compile_errors.txt
        return 1
    fi
    
    # Test 1.3: Check for compiler warnings
    print_section "Test 1.3: Compiler Warnings Check"
    if [ -s compile_errors.txt ]; then
        print_warning "Compilation produced warnings:"
        cat compile_errors.txt
    else
        print_success "No compiler warnings"
    fi
    
    # Test 1.4: Compile with strict flags
    print_section "Test 1.4: Strict Compilation"
    if gcc -o multithreaded multithreaded.c -pthread -Wall -Wextra -Werror -pedantic 2>strict_errors.txt; then
        print_success "Compilation successful with strict flags"
    else
        print_warning "Compilation with -Werror -pedantic failed (non-critical)"
        verbose_echo "$(cat strict_errors.txt)"
    fi
    
    # Test 1.5: Check if files_generator exists
    print_section "Test 1.5: Files Generator Existence"
    if [ -f "files_generator.sh" ] || [ -f "files_generator.py" ] || [ -f "files_generator.c" ]; then
        print_success "Files generator found"
        
        # Determine which generator to use
        if [ -f "files_generator.sh" ]; then
            FILES_GENERATOR="./files_generator.sh"
            chmod +x files_generator.sh
        elif [ -f "files_generator.py" ]; then
            FILES_GENERATOR="python3 files_generator.py"
        elif [ -f "files_generator.c" ]; then
            gcc -o files_generator files_generator.c
            FILES_GENERATOR="./files_generator"
        fi
    else
        print_fail "No files generator found"
        return 1
    fi
    
    rm -f compile_errors.txt strict_errors.txt
}

# Test 2: Basic Functionality Tests
test_basic_functionality() {
    print_header "TEST SUITE 2: BASIC FUNCTIONALITY"
    
    # Test 2.1: Program with no arguments
    print_section "Test 2.1: No Arguments Error Handling"
    if $MULTITHREADED_EXEC 2>/dev/null; then
        print_fail "Program should fail with no arguments"
    else
        print_success "Program correctly handles no arguments"
    fi
    
    # Test 2.2: Program with invalid thread count
    print_section "Test 2.2: Invalid Thread Count"
    if $MULTITHREADED_EXEC 0 test 2>/dev/null; then
        print_fail "Program should fail with thread count = 0"
    else
        print_success "Program correctly rejects invalid thread count"
    fi
    
    # Test 2.3: Program with negative thread count
    print_section "Test 2.3: Negative Thread Count"
    if $MULTITHREADED_EXEC -1 test 2>/dev/null; then
        print_fail "Program should fail with negative thread count"
    else
        print_success "Program correctly rejects negative thread count"
    fi
}

# Test 3: Single-Threaded Execution
test_single_threaded() {
    print_header "TEST SUITE 3: SINGLE-THREADED EXECUTION"
    
    # Test 3.1: Empty directory
    print_section "Test 3.1: Empty Files Directory"
    rm -rf files
    mkdir -p files
    
    if timeout 10 $MULTITHREADED_EXEC 1 empty >output_empty.txt 2>&1; then
        print_success "Handles empty directory (1 thread)"
        
        # Check if output file was created
        if [ -f "empty_1_file_links.txt" ]; then
            if [ ! -s "empty_1_file_links.txt" ]; then
                print_success "Output file is empty as expected"
            else
                print_fail "Output file should be empty for empty directory"
            fi
        else
            print_success "No output file created for empty directory (acceptable)"
        fi
    else
        print_fail "Program failed or timed out on empty directory"
    fi
    
    # Test 3.2: Single file, no links
    print_section "Test 3.2: Single File with No Links"
    rm -rf files
    mkdir -p files
    echo "hello world" > files/test.txt
    
    if timeout 10 $MULTITHREADED_EXEC 1 single >output_single.txt 2>&1; then
        print_success "Handles single file (1 thread)"
        
        if [ -f "single_1_file_links.txt" ]; then
            line_count=$(wc -l < single_1_file_links.txt)
            if [ "$line_count" -eq 1 ]; then
                print_success "Output has exactly 1 line"
                
                # Check format
                if grep -q "files/test.txt|test.txt|\[\]|\[\]" single_1_file_links.txt; then
                    print_success "Output format is correct"
                else
                    print_fail "Output format is incorrect"
                    verbose_echo "Expected: files/test.txt|test.txt|[]|[]"
                    verbose_echo "Got: $(cat single_1_file_links.txt)"
                fi
            else
                print_fail "Output should have exactly 1 line, got $line_count"
            fi
        else
            print_fail "Output file not created"
        fi
    else
        print_fail "Program failed or timed out"
    fi
    
    # Test 3.3: Two files with mutual links
    print_section "Test 3.3: Two Files with Mutual Links"
    rm -rf files
    mkdir -p files
    echo "file2.txt" > files/file1.txt
    echo "file1.txt" > files/file2.txt
    
    if timeout 10 $MULTITHREADED_EXEC 1 mutual >output_mutual.txt 2>&1; then
        print_success "Handles mutual links (1 thread)"
        
        if [ -f "mutual_1_file_links.txt" ]; then
            line_count=$(wc -l < mutual_1_file_links.txt)
            if [ "$line_count" -eq 2 ]; then
                print_success "Output has exactly 2 lines"
                
                # Check if both files have correct inlinks and outlinks
                if grep -q "|file1.txt|.*file2.txt.*|.*file2.txt.*" mutual_1_file_links.txt && \
                   grep -q "|file2.txt|.*file1.txt.*|.*file1.txt.*" mutual_1_file_links.txt; then
                    print_success "Mutual links detected correctly"
                else
                    print_fail "Mutual links not detected correctly"
                    verbose_echo "$(cat mutual_1_file_links.txt)"
                fi
            else
                print_fail "Output should have exactly 2 lines, got $line_count"
            fi
        else
            print_fail "Output file not created"
        fi
    else
        print_fail "Program failed or timed out"
    fi
    
    # Test 3.4: Self-reference should be ignored
    print_section "Test 3.4: Self-Reference Handling"
    rm -rf files
    mkdir -p files
    echo "selfref.txt some text" > files/selfref.txt
    
    if timeout 10 $MULTITHREADED_EXEC 1 selfref >output_selfref.txt 2>&1; then
        print_success "Handles self-reference (1 thread)"
        
        if [ -f "selfref_1_file_links.txt" ]; then
            # Self should not appear in inlinks or outlinks
            if grep -q "selfref.txt|selfref.txt|\[\]|\[\]" selfref_1_file_links.txt; then
                print_success "Self-reference correctly ignored"
            else
                print_fail "Self-reference not ignored"
                verbose_echo "$(cat selfref_1_file_links.txt)"
            fi
        else
            print_fail "Output file not created"
        fi
    else
        print_fail "Program failed or timed out"
    fi
    
    # Test 3.5: Nested directories
    print_section "Test 3.5: Nested Directory Structure"
    rm -rf files
    mkdir -p files/dir1/dir2/dir3
    echo "test content" > files/file1.txt
    echo "file1.txt" > files/dir1/file2.txt
    echo "file2.txt" > files/dir1/dir2/file3.txt
    echo "file3.txt" > files/dir1/dir2/dir3/file4.txt
    
    if timeout 10 $MULTITHREADED_EXEC 1 nested >output_nested.txt 2>&1; then
        print_success "Handles nested directories (1 thread)"
        
        if [ -f "nested_1_file_links.txt" ]; then
            line_count=$(wc -l < nested_1_file_links.txt)
            if [ "$line_count" -eq 4 ]; then
                print_success "All 4 files found in nested structure"
            else
                print_fail "Expected 4 files, found $line_count"
            fi
        else
            print_fail "Output file not created"
        fi
    else
        print_fail "Program failed or timed out"
    fi
}

# Test 4: Multi-Threaded Execution
test_multi_threaded() {
    print_header "TEST SUITE 4: MULTI-THREADED EXECUTION"
    
    # Test 4.1: Same test with different thread counts
    print_section "Test 4.1: Correctness with Multiple Threads"
    
    rm -rf files
    mkdir -p files/subdir1 files/subdir2
    echo "file2.txt file3.txt" > files/file1.txt
    echo "file1.txt file3.txt" > files/subdir1/file2.txt
    echo "file1.txt file2.txt" > files/subdir2/file3.txt
    
    # Run with 1, 2, 4, and 8 threads
    for threads in 1 2 4 8; do
        verbose_echo "Testing with $threads thread(s)..."
        
        if timeout 15 $MULTITHREADED_EXEC $threads multi$threads >output_multi$threads.txt 2>&1; then
            print_success "Execution with $threads thread(s) completed"
            
            if [ -f "multi${threads}_${threads}_file_links.txt" ]; then
                line_count=$(wc -l < "multi${threads}_${threads}_file_links.txt")
                if [ "$line_count" -eq 3 ]; then
                    print_success "Correct number of files with $threads thread(s)"
                else
                    print_fail "Expected 3 files with $threads thread(s), got $line_count"
                fi
            else
                print_fail "Output file not created for $threads thread(s)"
            fi
        else
            print_fail "Program failed or timed out with $threads thread(s)"
        fi
    done
    
    # Test 4.2: Compare outputs from different thread counts
    print_section "Test 4.2: Output Consistency Across Thread Counts"
    
    # Sort the output files for comparison (order may differ due to threading)
    for threads in 1 2 4 8; do
        if [ -f "multi${threads}_${threads}_file_links.txt" ]; then
            sort "multi${threads}_${threads}_file_links.txt" > "sorted_multi${threads}.txt"
        fi
    done
    
    # Compare sorted outputs
    all_match=true
    for threads in 2 4 8; do
        if [ -f "sorted_multi1.txt" ] && [ -f "sorted_multi${threads}.txt" ]; then
            if diff -q "sorted_multi1.txt" "sorted_multi${threads}.txt" >/dev/null; then
                print_success "Output with $threads thread(s) matches 1 thread output"
            else
                print_fail "Output with $threads thread(s) differs from 1 thread output"
                verbose_echo "Differences:"
                verbose_echo "$(diff sorted_multi1.txt sorted_multi${threads}.txt)"
                all_match=false
            fi
        fi
    done
    
    if [ "$all_match" = true ]; then
        print_success "All multi-threaded outputs are consistent"
    fi
}

# Test 5: Edge Cases
test_edge_cases() {
    print_header "TEST SUITE 5: EDGE CASES"
    
    # Test 5.1: Very long filenames
    print_section "Test 5.1: Long Filenames"
    rm -rf files
    mkdir -p files
    long_name="very_long_filename_that_is_used_to_test_buffer_handling_in_the_program.txt"
    echo "content" > "files/$long_name"
    
    if timeout 10 $MULTITHREADED_EXEC 1 longname >output_longname.txt 2>&1; then
        print_success "Handles long filenames"
    else
        print_fail "Failed with long filename"
    fi
    
    # Test 5.2: Special characters in filenames (if allowed)
    print_section "Test 5.2: Special Characters in Filenames"
    rm -rf files
    mkdir -p files
    echo "content" > "files/file-with-dashes.txt"
    echo "content" > "files/file_with_underscores.txt"
    echo "content" > "files/file.multiple.dots.txt"
    
    if timeout 10 $MULTITHREADED_EXEC 1 special >output_special.txt 2>&1; then
        print_success "Handles special characters in filenames"
        
        if [ -f "special_1_file_links.txt" ]; then
            line_count=$(wc -l < special_1_file_links.txt)
            if [ "$line_count" -eq 3 ]; then
                print_success "All files with special characters found"
            else
                print_fail "Expected 3 files, found $line_count"
            fi
        fi
    else
        print_fail "Failed with special characters in filenames"
    fi
    
    # Test 5.3: Large number of files
    print_section "Test 5.3: Large Number of Files"
    rm -rf files
    mkdir -p files
    
    for i in {1..50}; do
        echo "file$((i+1)).txt" > "files/file$i.txt"
    done
    echo "file1.txt" > files/file50.txt  # Close the loop
    
    if timeout 30 $MULTITHREADED_EXEC 4 largeset >output_largeset.txt 2>&1; then
        print_success "Handles large number of files (50 files, 4 threads)"
        
        if [ -f "largeset_4_file_links.txt" ]; then
            line_count=$(wc -l < largeset_4_file_links.txt)
            if [ "$line_count" -eq 50 ]; then
                print_success "All 50 files processed"
            else
                print_fail "Expected 50 files, found $line_count"
            fi
        fi
    else
        print_fail "Failed or timed out with large file set"
    fi
    
    # Test 5.4: Deep directory nesting
    print_section "Test 5.4: Deep Directory Nesting"
    rm -rf files
    mkdir -p files
    
    current="files"
    for i in {1..10}; do
        current="$current/level$i"
        mkdir -p "$current"
        echo "content" > "$current/file$i.txt"
    done
    
    if timeout 15 $MULTITHREADED_EXEC 2 deepnest >output_deepnest.txt 2>&1; then
        print_success "Handles deep directory nesting (10 levels, 2 threads)"
        
        if [ -f "deepnest_2_file_links.txt" ]; then
            line_count=$(wc -l < deepnest_2_file_links.txt)
            if [ "$line_count" -eq 10 ]; then
                print_success "All files in deep structure found"
            else
                print_fail "Expected 10 files, found $line_count"
            fi
        fi
    else
        print_fail "Failed with deep nesting"
    fi
    
    # Test 5.5: Empty files
    print_section "Test 5.5: Empty Files"
    rm -rf files
    mkdir -p files
    touch files/empty1.txt
    touch files/empty2.txt
    
    if timeout 10 $MULTITHREADED_EXEC 1 empty_files >output_empty_files.txt 2>&1; then
        print_success "Handles empty files"
        
        if [ -f "empty_files_1_file_links.txt" ]; then
            if grep -q "\[\]|\[\]" empty_files_1_file_links.txt; then
                print_success "Empty files have no links (as expected)"
            fi
        fi
    else
        print_fail "Failed with empty files"
    fi
    
    # Test 5.6: Files with only whitespace
    print_section "Test 5.6: Files with Whitespace Content"
    rm -rf files
    mkdir -p files
    echo "   " > files/whitespace.txt
    echo -e "\t\n" > files/tabs.txt
    
    if timeout 10 $MULTITHREADED_EXEC 1 whitespace >output_whitespace.txt 2>&1; then
        print_success "Handles files with whitespace content"
    else
        print_fail "Failed with whitespace content"
    fi
    
    # Test 5.7: Duplicate filenames in different directories
    print_section "Test 5.7: Duplicate Filenames in Different Directories"
    rm -rf files
    mkdir -p files/dir1 files/dir2
    echo "test.txt in dir2" > files/dir1/test.txt
    echo "test.txt in dir1" > files/dir2/test.txt
    
    if timeout 10 $MULTITHREADED_EXEC 2 duplicates >output_duplicates.txt 2>&1; then
        print_success "Handles duplicate filenames in different directories"
        
        if [ -f "duplicates_2_file_links.txt" ]; then
            # Both files should reference each other as they have same name
            test_count=$(grep -c "test.txt" duplicates_2_file_links.txt || true)
            if [ "$test_count" -eq 2 ]; then
                print_success "Both test.txt files processed"
            else
                print_warning "Unexpected handling of duplicate filenames"
            fi
        fi
    else
        print_fail "Failed with duplicate filenames"
    fi
}

# Test 6: Files Generator Structures
test_generated_structures() {
    print_header "TEST SUITE 6: GENERATED FILE STRUCTURES"
    
    if [ $QUICK_MODE -eq 1 ]; then
        print_info "Skipping generated structures tests in quick mode"
        return
    fi
    
    # Test each structure type if files_generator exists
    for structure in forest connected full random; do
        print_section "Test 6.$((structure_num++)): Generated $structure Structure"
        
        rm -rf files
        
        # Generate structure (adjust parameters as needed)
        if $FILES_GENERATOR 3 3 3 $structure >gen_output.txt 2>&1; then
            print_success "Generated $structure structure"
            
            # Test with different thread counts
            for threads in 1 4; do
                if timeout 30 $MULTITHREADED_EXEC $threads $structure >output_${structure}_${threads}.txt 2>&1; then
                    print_success "Processed $structure structure with $threads thread(s)"
                    
                    if [ -f "${structure}_${threads}_file_links.txt" ]; then
                        line_count=$(wc -l < "${structure}_${threads}_file_links.txt")
                        print_info "$structure structure has $line_count files"
                        
                        # Verify format
                        if grep -q "^files/.*|.*|\[.*\]|\[.*\]$" "${structure}_${threads}_file_links.txt"; then
                            print_success "Output format is correct for $structure"
                        else
                            print_fail "Output format is incorrect for $structure"
                        fi
                    else
                        print_fail "Output file not created for $structure with $threads thread(s)"
                    fi
                else
                    print_fail "Failed to process $structure structure with $threads thread(s)"
                fi
            done
            
            # Compare 1 thread vs 4 threads for same structure
            if [ -f "${structure}_1_file_links.txt" ] && [ -f "${structure}_4_file_links.txt" ]; then
                sort "${structure}_1_file_links.txt" > "sorted_${structure}_1.txt"
                sort "${structure}_4_file_links.txt" > "sorted_${structure}_4.txt"
                
                if diff -q "sorted_${structure}_1.txt" "sorted_${structure}_4.txt" >/dev/null; then
                    print_success "$structure: 1 thread and 4 thread outputs match"
                else
                    print_fail "$structure: outputs differ between 1 and 4 threads"
                    verbose_echo "$(diff sorted_${structure}_1.txt sorted_${structure}_4.txt | head -20)"
                fi
            fi
        else
            print_warning "Failed to generate $structure structure"
            verbose_echo "$(cat gen_output.txt)"
        fi
    done
}

# Test 7: Race Condition Detection
test_race_conditions() {
    print_header "TEST SUITE 7: RACE CONDITION DETECTION"
    
    # Test 7.1: Multiple runs should produce identical results
    print_section "Test 7.1: Consistency Across Multiple Runs"
    
    rm -rf files
    mkdir -p files/d1 files/d2 files/d3
    
    for i in {1..20}; do
        echo "file$((i+1)).txt file$((i+2)).txt" > "files/d$((i%3+1))/file$i.txt"
    done
    
    # Run 5 times with 8 threads
    for run in {1..5}; do
        verbose_echo "Run $run/5..."
        if timeout 20 $MULTITHREADED_EXEC 8 race$run >output_race$run.txt 2>&1; then
            if [ -f "race${run}_8_file_links.txt" ]; then
                sort "race${run}_8_file_links.txt" > "sorted_race$run.txt"
            fi
        else
            print_fail "Run $run failed or timed out"
        fi
    done
    
    # Compare all runs
    all_consistent=true
    for run in {2..5}; do
        if [ -f "sorted_race1.txt" ] && [ -f "sorted_race$run.txt" ]; then
            if diff -q "sorted_race1.txt" "sorted_race$run.txt" >/dev/null; then
                verbose_echo "Run $run matches run 1"
            else
                print_fail "Run $run differs from run 1 (possible race condition)"
                all_consistent=false
            fi
        fi
    done
    
    if [ "$all_consistent" = true ]; then
        print_success "All runs produced consistent results (no race conditions detected)"
    fi
    
    # Test 7.2: Stress test with many threads
    print_section "Test 7.2: Stress Test with High Thread Count"
    
    rm -rf files
    mkdir -p files
    for i in {1..30}; do
        echo "content $i" > "files/file$i.txt"
    done
    
    if timeout 30 $MULTITHREADED_EXEC 16 stress16 >output_stress16.txt 2>&1; then
        print_success "Stress test with 16 threads completed"
        
        if [ -f "stress16_16_file_links.txt" ]; then
            line_count=$(wc -l < stress16_16_file_links.txt)
            if [ "$line_count" -eq 30 ]; then
                print_success "All files processed with 16 threads"
            else
                print_fail "Expected 30 files, got $line_count with 16 threads"
            fi
        fi
    else
        print_fail "Stress test with 16 threads failed or timed out"
    fi
}

# Test 8: Memory Leak Detection
test_memory_leaks() {
    print_header "TEST SUITE 8: MEMORY LEAK DETECTION"
    
    if [ $SKIP_VALGRIND -eq 1 ]; then
        print_info "Skipping Valgrind tests (--skip-valgrind flag set)"
        return
    fi
    
    # Check if Valgrind is installed
    if ! command -v valgrind &> /dev/null; then
        print_warning "Valgrind not installed. Skipping memory leak tests."
        print_info "Install with: sudo apt-get install valgrind"
        return
    fi
    
    # Test 8.1: Simple case memory leak check
    print_section "Test 8.1: Memory Leaks - Simple Case (1 thread)"
    
    rm -rf files
    mkdir -p files
    echo "test" > files/test.txt
    
    if timeout 60 valgrind $VALGRIND_OPTS $MULTITHREADED_EXEC 1 valgrind1 >valgrind1.txt 2>&1; then
        if grep -q "All heap blocks were freed" valgrind1.txt || \
           grep -q "no leaks are possible" valgrind1.txt; then
            print_success "No memory leaks detected (1 thread)"
        else
            print_fail "Memory leaks detected (1 thread)"
            verbose_echo "$(grep -A 5 "LEAK SUMMARY" valgrind1.txt)"
        fi
    else
        print_fail "Valgrind test failed or timed out (1 thread)"
    fi
    
    # Test 8.2: Multi-threaded memory leak check
    print_section "Test 8.2: Memory Leaks - Multi-threaded (4 threads)"
    
    rm -rf files
    mkdir -p files/dir1 files/dir2
    for i in {1..10}; do
        echo "content $i" > "files/dir$((i%2+1))/file$i.txt"
    done
    
    if timeout 90 valgrind $VALGRIND_OPTS $MULTITHREADED_EXEC 4 valgrind4 >valgrind4.txt 2>&1; then
        if grep -q "All heap blocks were freed" valgrind4.txt || \
           grep -q "no leaks are possible" valgrind4.txt; then
            print_success "No memory leaks detected (4 threads)"
        else
            print_fail "Memory leaks detected (4 threads)"
            verbose_echo "$(grep -A 5 "LEAK SUMMARY" valgrind4.txt)"
        fi
    else
        print_fail "Valgrind test failed or timed out (4 threads)"
    fi
    
    # Test 8.3: Race condition detection with Helgrind
    print_section "Test 8.3: Race Conditions - Helgrind"
    
    rm -rf files
    mkdir -p files
    for i in {1..15}; do
        echo "file$((i+1)).txt" > "files/file$i.txt"
    done
    
    if timeout 120 valgrind --tool=helgrind --log-file=helgrind.txt $MULTITHREADED_EXEC 4 helgrind >helgrind_output.txt 2>&1; then
        if grep -q "ERROR SUMMARY: 0 errors" helgrind.txt; then
            print_success "No race conditions detected by Helgrind"
        else
            error_count=$(grep -c "Possible data race" helgrind.txt || echo "0")
            if [ "$error_count" -gt 0 ]; then
                print_fail "Helgrind detected $error_count possible data race(s)"
                verbose_echo "$(grep -A 3 "Possible data race" helgrind.txt | head -20)"
            else
                print_warning "Helgrind reported errors but no data races found"
            fi
        fi
    else
        print_warning "Helgrind test failed or timed out (non-critical)"
    fi
    
    # Test 8.4: Check for file descriptor leaks
    print_section "Test 8.4: File Descriptor Leaks"
    
    rm -rf files
    mkdir -p files
    for i in {1..20}; do
        echo "content" > "files/file$i.txt"
    done
    
    # Count open file descriptors before
    fd_before=$(lsof -p $ 2>/dev/null | wc -l || echo "0")
    
    if timeout 30 $MULTITHREADED_EXEC 4 fdtest >output_fdtest.txt 2>&1; then
        print_success "File descriptor test completed"
        
        # Note: Direct FD leak detection is complex; Valgrind handles most cases
        print_info "Use Valgrind output above for comprehensive FD leak detection"
    else
        print_fail "File descriptor test failed"
    fi
}

# Test 9: Output Format Validation
test_output_format() {
    print_header "TEST SUITE 9: OUTPUT FORMAT VALIDATION"
    
    # Test 9.1: Correct format structure
    print_section "Test 9.1: Output Format Structure"
    
    rm -rf files
    mkdir -p files
    echo "file2.txt" > files/file1.txt
    echo "file1.txt" > files/file2.txt
    
    if timeout 10 $MULTITHREADED_EXEC 1 format >output_format.txt 2>&1; then
        if [ -f "format_1_file_links.txt" ]; then
            # Check format: path|name|[inlinks]|[outlinks]
            if grep -qE "^files/[^|]+\|[^|]+\|\[[^\]]*\]\|\[[^\]]*\]$" format_1_file_links.txt; then
                print_success "Output follows correct format"
            else
                print_fail "Output format is incorrect"
                verbose_echo "$(cat format_1_file_links.txt)"
            fi
            
            # Check that paths start with "files/"
            if grep -qv "^files/" format_1_file_links.txt; then
                print_fail "Some paths don't start with 'files/'"
            else
                print_success "All paths start with 'files/'"
            fi
            
            # Check for proper pipe delimiter usage
            pipe_count=$(head -1 format_1_file_links.txt | grep -o "|" | wc -l)
            if [ "$pipe_count" -eq 3 ]; then
                print_success "Correct number of pipe delimiters"
            else
                print_fail "Incorrect number of pipe delimiters (expected 3, got $pipe_count)"
            fi
        else
            print_fail "Output file not created"
        fi
    else
        print_fail "Program failed"
    fi
    
    # Test 9.2: Comma-separated lists
    print_section "Test 9.2: Comma-Separated Link Lists"
    
    rm -rf files
    mkdir -p files
    echo "file2.txt file3.txt file4.txt" > files/file1.txt
    touch files/file2.txt files/file3.txt files/file4.txt
    
    if timeout 10 $MULTITHREADED_EXEC 1 commas >output_commas.txt 2>&1; then
        if [ -f "commas_1_file_links.txt" ]; then
            # Check for comma separation in outlinks
            if grep -q "file1.txt.*\[.*,.*,.*\]" commas_1_file_links.txt; then
                print_success "Multiple outlinks are comma-separated"
            else
                print_warning "Could not verify comma separation (may not be applicable)"
            fi
        fi
    else
        print_fail "Program failed"
    fi
    
    # Test 9.3: No trailing/leading whitespace
    print_section "Test 9.3: Whitespace Handling"
    
    if [ -f "format_1_file_links.txt" ]; then
        if grep -q "^ \| $" format_1_file_links.txt; then
            print_fail "Output contains leading or trailing whitespace"
        else
            print_success "No leading/trailing whitespace in output"
        fi
    fi
    
    # Test 9.4: Sorted lists (if required)
    print_section "Test 9.4: Link List Ordering"
    
    rm -rf files
    mkdir -p files
    echo "zebra.txt alpha.txt middle.txt" > files/test.txt
    touch files/zebra.txt files/alpha.txt files/middle.txt
    
    if timeout 10 $MULTITHREADED_EXEC 1 sorted >output_sorted.txt 2>&1; then
        if [ -f "sorted_1_file_links.txt" ]; then
            # Extract outlinks and check if sorted
            outlinks=$(grep "test.txt" sorted_1_file_links.txt | sed 's/.*|\[.*\]|\[\(.*\)\]/\1/')
            if [[ "$outlinks" == *"alpha.txt"*"middle.txt"*"zebra.txt"* ]]; then
                print_success "Outlinks are sorted alphabetically"
            else
                print_info "Outlinks may not be sorted (check if required by spec)"
                verbose_echo "Outlinks: $outlinks"
            fi
        fi
    else
        print_fail "Program failed"
    fi
}

# Test 10: Performance Tests
test_performance() {
    print_header "TEST SUITE 10: PERFORMANCE TESTS"
    
    if [ $QUICK_MODE -eq 1 ]; then
        print_info "Skipping performance tests in quick mode"
        return
    fi
    
    # Test 10.1: Speedup with increasing threads
    print_section "Test 10.1: Thread Scalability"
    
    rm -rf files
    mkdir -p files
    for i in {1..100}; do
        echo "file$((i+1)).txt file$((i+2)).txt" > "files/file$i.txt"
    done
    
    declare -A times
    
    for threads in 1 2 4 8; do
        verbose_echo "Testing performance with $threads thread(s)..."
        
        start_time=$(date +%s.%N)
        if timeout 60 $MULTITHREADED_EXEC $threads perf$threads >output_perf$threads.txt 2>&1; then
            end_time=$(date +%s.%N)
            elapsed=$(echo "$end_time - $start_time" | bc)
            times[$threads]=$elapsed
            print_info "$threads thread(s): ${elapsed}s"
        else
            print_fail "Performance test with $threads thread(s) failed"
        fi
    done
    
    # Check if we got speedup
    if [ -n "${times[1]}" ] && [ -n "${times[4]}" ]; then
        speedup=$(echo "scale=2; ${times[1]} / ${times[4]}" | bc)
        print_info "Speedup (1 thread vs 4 threads): ${speedup}x"
        
        if (( $(echo "$speedup > 1.5" | bc -l) )); then
            print_success "Reasonable speedup achieved with multiple threads"
        else
            print_warning "Limited speedup with multiple threads (expected with I/O bound tasks)"
        fi
    fi
    
    # Test 10.2: Large-scale test
    print_section "Test 10.2: Large-Scale Stress Test"
    
    if [ $QUICK_MODE -eq 0 ]; then
        rm -rf files
        mkdir -p files
        
        for i in {1..200}; do
            links=""
            for j in {1..5}; do
                target=$((RANDOM % 200 + 1))
                links="$links file$target.txt"
            done
            echo "$links" > "files/file$i.txt"
        done
        
        if timeout 120 $MULTITHREADED_EXEC 8 largescale >output_largescale.txt 2>&1; then
            print_success "Large-scale test (200 files, 8 threads) completed"
            
            if [ -f "largescale_8_file_links.txt" ]; then
                line_count=$(wc -l < largescale_8_file_links.txt)
                if [ "$line_count" -eq 200 ]; then
                    print_success "All 200 files processed correctly"
                else
                    print_fail "Expected 200 files, got $line_count"
                fi
            fi
        else
            print_fail "Large-scale test failed or timed out"
        fi
    fi
}

# Test 11: Error Handling
test_error_handling() {
    print_header "TEST SUITE 11: ERROR HANDLING"
    
    # Test 11.1: Non-existent files directory
    print_section "Test 11.1: Non-existent Files Directory"
    
    rm -rf files
    
    if timeout 5 $MULTITHREADED_EXEC 1 nofiles 2>error_nofiles.txt; then
        # Program should handle gracefully
        print_success "Handles non-existent files directory gracefully"
    else
        # Check if it's a clean exit
        exit_code=$?
        if [ $exit_code -ne 124 ]; then
            print_success "Program exits cleanly when files directory doesn't exist"
        else
            print_fail "Program timed out with non-existent directory"
        fi
    fi
    
    # Test 11.2: Read-only files directory
    print_section "Test 11.2: Read-Only Files Directory"
    
    rm -rf files
    mkdir -p files
    echo "content" > files/test.txt
    chmod -w files
    
    if timeout 10 $MULTITHREADED_EXEC 1 readonly >output_readonly.txt 2>&1; then
        print_success "Handles read-only directory"
        
        # Output file should still be created in current directory
        if [ -f "readonly_1_file_links.txt" ]; then
            print_success "Output file created despite read-only input directory"
        fi
    else
        print_warning "Failed with read-only directory (may be expected)"
    fi
    
    chmod +w files
    
    # Test 11.3: Extremely large thread count
    print_section "Test 11.3: Extremely Large Thread Count"
    
    rm -rf files
    mkdir -p files
    echo "test" > files/test.txt
    
    if timeout 15 $MULTITHREADED_EXEC 1000 bigthreads >output_bigthreads.txt 2>&1; then
        print_warning "Program accepted 1000 threads (consider adding limit)"
    else
        print_info "Program with 1000 threads failed or timed out (may be expected)"
    fi
}

# Test 12: Comprehensive Integration Test
test_integration() {
    print_header "TEST SUITE 12: COMPREHENSIVE INTEGRATION TEST"
    
    print_section "Test 12.1: Full Workflow Test"
    
    # Generate a realistic structure
    rm -rf files
    if $FILES_GENERATOR 5 3 3 connected >gen_integration.txt 2>&1; then
        print_success "Generated connected structure for integration test"
        
        # Count total files
        total_files=$(find files -type f | wc -l)
        print_info "Generated $total_files files"
        
        # Test with multiple thread configurations
        for threads in 1 2 4 8; do
            if timeout 45 $MULTITHREADED_EXEC $threads integration$threads >output_integration$threads.txt 2>&1; then
                print_success "Integration test passed with $threads thread(s)"
                
                if [ -f "integration${threads}_${threads}_file_links.txt" ]; then
                    line_count=$(wc -l < "integration${threads}_${threads}_file_links.txt")
                    
                    if [ "$line_count" -eq "$total_files" ]; then
                        print_success "All $total_files files accounted for ($threads threads)"
                    else
                        print_fail "File count mismatch: expected $total_files, got $line_count ($threads threads)"
                    fi
                    
                    # Verify all inlinks/outlinks are valid filenames
                    if grep -qE "\[[a-zA-Z0-9_.-]+(,[a-zA-Z0-9_.-]+)*\]" "integration${threads}_${threads}_file_links.txt"; then
                        print_success "All links appear valid ($threads threads)"
                    fi
                fi
            else
                print_fail "Integration test failed or timed out with $threads thread(s)"
            fi
        done
        
        # Verify consistency across all thread counts
        print_section "Test 12.2: Cross-Thread Consistency"
        
        all_match=true
        for threads in 1 2 4 8; do
            if [ -f "integration${threads}_${threads}_file_links.txt" ]; then
                sort "integration${threads}_${threads}_file_links.txt" > "sorted_integration${threads}.txt"
            fi
        done
        
        for threads in 2 4 8; do
            if [ -f "sorted_integration1.txt" ] && [ -f "sorted_integration${threads}.txt" ]; then
                if diff -q "sorted_integration1.txt" "sorted_integration${threads}.txt" >/dev/null; then
                    verbose_echo "Integration test: $threads threads matches 1 thread"
                else
                    print_fail "Integration test: $threads threads differs from 1 thread"
                    all_match=false
                fi
            fi
        done
        
        if [ "$all_match" = true ]; then
            print_success "All thread counts produce consistent results"
        fi
    else
        print_fail "Failed to generate structure for integration test"
    fi
}

# Summary and Cleanup
print_summary() {
    print_header "TEST SUMMARY"
    
    echo -e "${BOLD}Total Tests:${NC} $TEST_TOTAL"
    echo -e "${GREEN}Passed:${NC} $TEST_PASSED"
    echo -e "${RED}Failed:${NC} $TEST_FAILED"
    echo ""
    
    if [ $TEST_FAILED -eq 0 ]; then
        echo -e "${GREEN}${BOLD} ALL TESTS PASSED! ${NC}"
        echo ""
        echo "Your implementation appears to be working correctly!"
        echo "Remember to:"
        echo "  - Test with different file structures"
        echo "  - Run Valgrind if skipped"
        echo "  - Review any warnings"
        return 0
    else
        echo -e "${RED}${BOLD} SOME TESTS FAILED ${NC}"
        echo ""
        echo "Please review the failed tests above and fix the issues."
        echo "Use --verbose flag for more detailed output."
        return 1
    fi
}

main() {
    print_header "CS 140 Project 2 Part 1 - Sanity Check"
    echo "Multi-threaded Grep Runner Test Suite"
    echo ""
    
    # Parse arguments
    parse_args "$@"
    
    # Setup
    setup
    
    # Run test suites
    test_compilation || { print_fail "Compilation failed. Aborting."; exit 1; }
    test_basic_functionality
    test_single_threaded
    test_multi_threaded
    test_edge_cases
    test_generated_structures
    test_race_conditions
    test_memory_leaks
    test_output_format
    test_performance
    test_error_handling
    test_integration
    
    # Teardown
    teardown
    
    # Print summary and exit
    print_summary
    exit $?
}

# Trap to ensure cleanup on exit
trap cleanup EXIT

# Run main function
main "$@"