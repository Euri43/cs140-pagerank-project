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
CSR_EXEC="./CSR"
CSR_TEST_EXEC="./csr_tester"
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
                print_header "Sanity Check Script Help"
                echo "Usage: ./sanity_check.sh [OPTIONS]"
                echo
                echo "Options:"
                echo "  --verbose   Enable verbose output"
                echo "  --quick     Skip expensive tests"
                echo "  --help      Show this help message"
                exit 0 ;;
            *)
                echo "Unknown option: $1"
                exit 1 ;;
        esac
        shift
    done
}

# Setup & teardown
setup() {
    print_section "Setting Up Test Environment"

    mkdir -p "$TEST_DIR"
    cd "$TEST_DIR" || exit 1

    # Backup existing files/ directory (if any)
    if [ -d "../$FILES_DIR" ]; then
        verbose_echo "Backing up existing files directory"
        rm -rf "../$BACKUP_DIR"
        cp -r "../$FILES_DIR" "../$BACKUP_DIR"
    fi

    print_info "Test environment ready"
}

teardown() {
    print_section "Tearing Down Test Environment"

    cd .. || exit 1

    # Restore original files/directory
    if [ -d "$BACKUP_DIR" ]; then
        verbose_echo "Restoring original files directory"
        rm -rf "$FILES_DIR"
        mv "$BACKUP_DIR" "$FILES_DIR"
    fi

    rm -rf "$TEST_DIR"
    print_info "Environment restored"
}

# Compilation tests
test_compilation() {
    print_header "TEST SUITE 1: COMPILATION CHECKS"

    # Test 1.1: Check if the source file exists
    print_section "Test 1.1: Source File Existence"
    if [ -f "../multithreaded.c" ]; then
        print_success "multithreaded.c exists"
    else
        print_fail "multithreaded.c not found"
        return 1
    fi

    # Test 1.2: Compile using standard flags (-Wall -Wextra) with pthread
    print_section "Test 1.2: Compile Standard Flags"
    if gcc -o multithreaded ../multithreaded.c -pthread -Wall -Wextra 2>compile_errors.txt; then
        print_success "Compilation successful (-Wall -Wextra)"
    else
        print_fail "Compilation failed"
        cat compile_errors.txt
        return 1
    fi

    # Test 1.3: Check for compiler warnings
    print_section "Test 1.3: Compiler Warnings"
    if [ -s compile_errors.txt ]; then
        print_warning "Compilation produced warnings:"
        cat compile_errors.txt
    else
        print_success "No warnings"
    fi

    # Test 1.4: Compile CSR
    print_section "Test 1.4: Compile CSR"
    if gcc -o CSR ../CSR.c -Wall -Wextra 2>csr_errors.txt; then
        print_success "CSR compiled"
    else
        print_fail "CSR compilation failed"
        cat csr_errors.txt
        return 1
    fi

    # Test 1.5: Compile CSR Tester
    print_section "Test 1.5: Compile CSR Tester"
    if gcc -o csr_tester ../csr_tester.c -Wall -Wextra 2>csrtest_errors.txt; then
        print_success "CSR tester compiled"
    else
        print_fail "CSR tester compilation failed"
        cat csrtest_errors.txt
        return 1
    fi

    # Cleanup temporary compilation output
    rm -f compile_errors.txt
    rm -f csr_errors.txt
    rm -f csrtest_errors.txt
}

# "STRUCT N file links.txt" for spec compliance
check_output_file() {
    local label="$1"
    local expected_lines="$2"
    local file="STRUCT N file links.txt"

    if [ ! -f "$file" ]; then
        print_fail "$label output file not created"
        return
    fi

    print_success "$label output file exists"

    if [ -n "$expected_lines" ]; then
        local lines
        lines=$(wc -l <"$file")
        if [ "$lines" -eq "$expected_lines" ]; then
            print_success "$label has $expected_lines line(s)"
        else
            print_fail "$label expected $expected_lines lines, got $lines"
        fi
    fi
}

# Single-threaded test
test_single_threaded() {
    print_header "TEST SUITE 2: SINGLE-THREADED EXECUTION"

    rm -rf files
    mkdir -p files
    echo "hello world" > files/test.txt

    if timeout 10 "$MULTITHREADED_EXEC" 1; then
        print_success "Program ran successfully with 1 thread"
        check_output_file "Single-threaded run" 1
    else
        print_fail "Program failed or timed out (1 thread)"
    fi
}

# Generated-structure tests
test_generated_structures() {
    print_header "TEST SUITE 3: GENERATED STRUCTURES"

    if [[ $QUICK_MODE -eq 1 ]]; then
        print_info "Skipping generated structure tests (quick mode)"
        return
    fi

    for structure in forest connected full random; do
        print_section "Test 3.$((structure_num++)): $structure structure"

        rm -rf files

        if "${FILES_GENERATOR[@]}" 3 3 3 "$structure" >gen_output.txt 2>&1; then
            print_success "Generated $structure structure"

            if timeout 15 "$MULTITHREADED_EXEC" 1; then
                check_output_file "$structure (1 thread)"
            else
                print_fail "$structure processing failed"
            fi
        else
            print_fail "Failed to generate $structure structure"
            verbose_echo "$(cat gen_output.txt)"
        fi
    done
}

test_csr() {
    print_header "TEST SUITE 4: CSR DATA STRUCTURE VALIDATION"

    if [[ ! -x "$CSR_EXEC" ]]; then
        print_fail "CSR executable not found or not executable"
        return
    fi

    print_section "Test 4.1: Deterministic Graph Generation"

    rm -rf files
    mkdir -p files

    # Small deterministic graph with a dangling node
    # 0 -> 1,2
    # 1 -> 2
    # 2 -> (dangling)
    cat > "STRUCT N file links.txt" <<EOF
0|files/0|[]|[files/1,files/2]
1|files/1|[files/0]|[files/2]
2|files/2|[files/0,files/1]|[]
EOF
    print_success "Deterministic graph created (includes dangling node)"

    print_section "Test 4.2: CSR Construction & Disk I/O"

    if timeout 10 "$CSR_EXEC" "STRUCT N file links.txt" files/graph.csr files/nodes.txt; then
        print_success "CSR file constructed"
    else
        print_fail "CSR construction failed"
        return
    fi

    [[ -s files/graph.csr ]] \
        && print_success "CSR binary file is non-empty" \
        || print_fail "CSR binary file is empty or missing"
}

test_csr_internals() {
    print_header "TEST SUITE 5: CSR INTERNAL UNIT TESTS"

    print_section "Test 5.1: Compiling CSR Testing File"
    
    if [ ! -f "$CSR_TEST_EXEC" ]; then
        print_fail "Failed to compile csr_tester"
        return
    fi

    if timeout 10 "$CSR_TEST_EXEC"; then
        print_success "CSR internal unit tests passed"
    else
        print_fail "CSR internal unit tests failed"
    fi
}

# Main execution
parse_args "$@"
setup
test_compilation
test_single_threaded
test_generated_structures
test_csr
test_csr_internals
teardown

echo
echo -e "${BOLD}=== SUMMARY ===${NC}"
echo "Passed: $TEST_PASSED / $TEST_TOTAL"
echo "Failed: $TEST_FAILED / $TEST_TOTAL"

[[ $TEST_FAILED -eq 0 ]] \
    && echo -e "${GREEN}All sanity checks passed.${NC}" \
    || echo -e "${RED}Some sanity checks failed.${NC}"
