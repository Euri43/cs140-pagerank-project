#!/bin/bash

# Global flags & counters
VERBOSE=0
QUICK_MODE=0
TEST_PASSED=0
TEST_FAILED=0
TEST_TOTAL=0
structure_num=1   # initialize structure counter for Test 6

# Color codes
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
MAGENTA='\033[0;35m'
CYAN='\033[0;36m'
BOLD='\033[1m'
NC='\033[0m'

# Directories
TEST_DIR="test_sanity"
FILES_DIR="files"
BACKUP_DIR="files_backup"

# Executables
MULTITHREADED_EXEC="./multithreaded"
FILES_GENERATOR=(python3 ../files_generator.py)  # safer array invocation

# Print helpers
print_header() {
    echo -e "${BOLD}${BLUE}=============================================================================${NC}"
    echo -e "${BOLD}$1${NC}"
    echo -e "${BOLD}${BLUE}=============================================================================${NC}"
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
    [[ $VERBOSE -eq 1 ]] && echo -e "${MAGENTA}[VERBOSE]${NC} $1"
}

# Argument parser
parse_args() {
    while [[ $# -gt 0 ]]; do
        case $1 in
            --verbose) VERBOSE=1 ;;
            --quick) QUICK_MODE=1 ;;
            --help)
                print_header "Help - Sanity Check Script"
                echo "Usage: ./sanity_check.sh [OPTIONS]"
                echo "Options:"
                echo "  --verbose         Enable verbose output"
                echo "  --quick           Run only essential tests"
                echo "  --help            Show this help message"
                exit 0 ;;
            *) echo "Unknown option: $1"; exit 1 ;;
        esac
        shift
    done
}

# -----------------------------
# Cleanup function
# -----------------------------
cleanup() {
    verbose_echo "Cleaning up test artifacts..."
    rm -rf "$TEST_DIR" 2>/dev/null
    rm -f "STRUCT N file links.txt" 2>/dev/null   # must be in quotes due to spaces
    rm -f core.* 2>/dev/null
}

# -----------------------------
# Setup/Teardown
# -----------------------------
setup() {
    print_section "Setting Up Test Environment"
    mkdir -p "$TEST_DIR"
    cd "$TEST_DIR" || exit 1

    # Backup original files directory if exists
    if [ -d "../$FILES_DIR" ]; then
        verbose_echo "Backing up existing files directory..."
        cp -r "../$FILES_DIR" "../$BACKUP_DIR"
    fi
    print_info "Test environment ready"
}

teardown() {
    print_section "Tearing Down Test Environment"
    cd ..
    # Restore backup if exists
    if [ -d "$BACKUP_DIR" ]; then
        verbose_echo "Restoring original files directory..."
        rm -rf "$FILES_DIR"
        mv "$BACKUP_DIR" "$FILES_DIR"
    fi
    rm -rf "$TEST_DIR"
    print_info "Environment restored"
}

# -----------------------------
# Compilation test (updated for Project 2)
# -----------------------------
test_compilation() {
    print_header "TEST SUITE 1: COMPILATION CHECKS"
    
    print_section "Test 1.1: Source File Existence"
    if [ -f "../multithreaded.c" ]; then
        print_success "multithreaded.c exists"
    else
        print_fail "multithreaded.c not found"
        return 1
    fi

    print_section "Test 1.2: Compile Standard Flags"
    if gcc -o multithreaded ../multithreaded.c -pthread -Wall -Wextra 2>compile_errors.txt; then
        print_success "Compilation successful (-Wall -Wextra)"
    else
        print_fail "Compilation failed"
        cat compile_errors.txt
        return 1
    fi

    print_section "Test 1.3: Compiler Warnings"
    [ -s compile_errors.txt ] && print_warning "Compilation produced warnings:" && cat compile_errors.txt || print_success "No warnings"

    rm -f compile_errors.txt
}

# -----------------------------
# Example: Updated output filenames
# Everywhere *_file_links.txt must now be:
# "STRUCT N file links.txt" for spec compliance
# -----------------------------
check_output_file() {
    # $1 = logical name, $2 = expected line count (optional)
    file="STRUCT N file links.txt"
    if [ -f "$file" ]; then
        print_success "$1 output file exists"
        if [ -n "$2" ]; then
            lines=$(wc -l <"$file")
            if [ "$lines" -eq "$2" ]; then
                print_success "$1 has $2 lines as expected"
            else
                print_fail "$1 expected $2 lines, got $lines"
            fi
        fi
    else
        print_fail "$1 output file not created"
    fi
}

# -----------------------------
# Example usage in single-threaded test
# -----------------------------
test_single_threaded() {
    print_header "TEST SUITE 3: SINGLE-THREADED EXECUTION"
    rm -rf files
    mkdir -p files
    echo "hello world" > files/test.txt

    # Fix: pass structure type explicitly so executable generates file itself
    if timeout 10 $MULTITHREADED_EXEC 1 "single"; then
        print_success "Program ran successfully (1 thread)"
        check_output_file "Single-threaded run" 1
    else
        print_fail "Program failed or timed out (1 thread)"
    fi
}

# -----------------------------
# Test 6: Files Generator structures updated for spec filenames
# -----------------------------
test_generated_structures() {
    print_header "TEST SUITE 6: GENERATED FILE STRUCTURES"
    [[ $QUICK_MODE -eq 1 ]] && { print_info "Skipping generated structures tests"; return; }

    for structure in forest connected full random; do
        print_section "Test 6.$((structure_num++)): $structure structure"
        rm -rf files

        # Generate using array safely
        if "${FILES_GENERATOR[@]}" 3 3 3 "$structure" >gen_output.txt 2>&1; then
            print_success "Generated $structure"
            
            if timeout 15 $MULTITHREADED_EXEC 1 "$structure"; then
                check_output_file "$structure (1 thread)"
            else
                print_fail "$structure processing failed (1 thread)"
            fi
        else
            print_fail "Failed to generate $structure structure"
            verbose_echo "$(cat gen_output.txt)"
        fi
    done
}

# -----------------------------
# Main execution
# -----------------------------
parse_args "$@"
cleanup
setup
test_compilation
test_single_threaded
test_generated_structures
teardown

echo -e "\n=== SUMMARY ==="
echo "Passed: $TEST_PASSED / $TEST_TOTAL"
echo "Failed: $TEST_FAILED / $TEST_TOTAL"
