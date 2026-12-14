#!/usr/bin/env bash
# Runs every test program and compares the compiler's behaviour with the
# saved expected results.
#
#   tests/run_tests.sh [path/to/citu.exe]           run all tests
#   tests/run_tests.sh [path/to/citu.exe] --update  save current results as expected
#
# Test folders:
#   tests/check/    runs "citu <file> --check"    and compares exit code, stdout, stderr
#   tests/codegen/  runs "citu <file> --codegen"  and also compares the .tac and .s files
#   tests/trace/    runs "citu <file>"            (full parser trace and symbol table)
#   tests/ast/      runs "citu <file> --ast"      and compares the printed AST
#   tests/run/      runs "citu <file> --run-tac"  and compares the final variable values
#   tests/blocks/   runs "citu <file> --blocks"   and compares the basic blocks
#   tests/exe/      runs "citu <file> -o program.exe", then runs the program
#                   and compares what it prints (needs gcc on the PATH)
#
# A test may add options in <name>.flags (one line, for example "-O1").
# Expected results live next to each program: <name>.expected, and for codegen
# tests also <name>.citu.tac.expected and <name>.citu.s.expected.
# Line endings are ignored, so the same files work on Windows and Linux.

tests_dir="$(cd "$(dirname "$0")" && pwd)"
project_dir="$(dirname "$tests_dir")"

compiler=""
update=0
for arg in "$@"; do
    if [ "$arg" = "--update" ]; then
        update=1
    else
        compiler="$arg"
    fi
done
if [ -z "$compiler" ]; then
    for candidate in "$project_dir/build/citu.exe" "$project_dir/build/citu"; do
        if [ -f "$candidate" ]; then
            compiler="$candidate"
            break
        fi
    done
fi
if [ -z "$compiler" ] || [ ! -f "$compiler" ]; then
    echo "Compiler not found. Build it first, or pass its path as the first argument."
    exit 2
fi
compiler="$(cd "$(dirname "$compiler")" && pwd)/$(basename "$compiler")"

out_root="$tests_dir/out"
passed=0
failed=0

# Prints a file without carriage returns, or nothing if it does not exist.
clean() {
    if [ -f "$1" ]; then
        tr -d '\r' < "$1"
    fi
}

# Writes the exit code, stdout and stderr of one run in a single text block.
describe_run() {
    echo "exit: $1"
    echo "--- stdout"
    clean "$2"
    echo "--- stderr"
    clean "$3"
}

# Compares (or, with --update, saves) one expected file.
check_file() {
    local actual="$1" expected="$2"
    if [ "$update" -eq 1 ]; then
        if [ -f "$actual" ]; then
            clean "$actual" > "$expected"
        else
            rm -f "$expected"
        fi
        return 0
    fi
    if [ ! -f "$expected" ] && [ ! -f "$actual" ]; then
        return 0
    fi
    if ! diff -u --label "expected" --label "actual" <(clean "$expected") <(clean "$actual") > "$actual.diff"; then
        echo "    mismatch in $(basename "$expected"):"
        sed 's/^/      /' "$actual.diff"
        return 1
    fi
    return 0
}

run_one() {
    local mode="$1" source="$2"
    local name work flags=() extra=() status ok=0
    name="$(basename "$source" .citu)"
    work="$out_root/$mode/$name"
    rm -rf "$work"
    mkdir -p "$work"
    cp "$source" "$work/$name.citu"

    case "$mode" in
        check) flags=(--check) ;;
        codegen) flags=(--codegen) ;;
        ast) flags=(--ast) ;;
        run) flags=(--run-tac) ;;
        blocks) flags=(--blocks) ;;
        exe) flags=(-o program.exe) ;;
    esac
    if [ -f "${source%.citu}.flags" ]; then
        # Extra options for this test, such as -O1, on one line.
        read -r -a extra < "${source%.citu}.flags"
        flags+=("${extra[@]}")
    fi
    (cd "$work" && "$compiler" "$name.citu" "${flags[@]}" > stdout.txt 2> stderr.txt)
    status=$?
    if [ "$mode" = "exe" ] && [ "$status" -eq 0 ]; then
        # Compare what the program prints, not the compiler's own messages.
        (cd "$work" && ./program.exe > stdout.txt 2> stderr.txt)
        status=$?
    fi
    describe_run "$status" "$work/stdout.txt" "$work/stderr.txt" > "$work/result.txt"

    local dir
    dir="$(dirname "$source")"
    check_file "$work/result.txt" "$dir/$name.expected" || ok=1
    if [ "$mode" = "codegen" ]; then
        check_file "$work/$name.citu.tac" "$dir/$name.citu.tac.expected" || ok=1
        check_file "$work/$name.citu.s" "$dir/$name.citu.s.expected" || ok=1
    fi

    if [ "$update" -eq 1 ]; then
        echo "saved   $mode/$name"
    elif [ "$ok" -eq 0 ]; then
        echo "PASS    $mode/$name"
        passed=$((passed + 1))
    else
        echo "FAIL    $mode/$name"
        failed=$((failed + 1))
    fi
}

for mode in check codegen trace ast run blocks exe; do
    for source in "$tests_dir/$mode"/*.citu; do
        [ -f "$source" ] && run_one "$mode" "$source"
    done
done

if [ "$update" -eq 1 ]; then
    echo "Expected results updated. Review them with: git diff tests/"
    exit 0
fi
echo
echo "$passed passed, $failed failed"
[ "$failed" -eq 0 ]
