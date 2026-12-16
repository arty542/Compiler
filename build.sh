#!/usr/bin/env bash
# Builds the Citu compiler from every .cpp file under src/.
#   ./build.sh            -> build/citu.exe on Windows (Git Bash), build/citu elsewhere
set -e
cd "$(dirname "$0")"
shopt -s globstar
output=build/citu
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) output=build/citu.exe ;;
esac
mkdir -p build
g++ -std=c++17 -Wall -Wextra -O2 -I src src/**/*.cpp -o "$output"
echo "Built $output"
