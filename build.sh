#!/usr/bin/env bash
# Builds the Citu compiler from every .cpp file in the project folder.
#   ./build.sh            -> build/citu.exe on Windows (Git Bash), build/citu elsewhere
set -e
cd "$(dirname "$0")"
output=build/citu
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) output=build/citu.exe ;;
esac
mkdir -p build
g++ -std=c++17 -Wall -Wextra -O2 *.cpp -o "$output"
echo "Built $output"
