#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<USAGE
Usage: ./build.sh [debug|release] [options]

Cross-compiles the SDK and SDKExample.dll for Windows with MinGW-w64.

Options:
  --clean         Delete the build cache before configuring
  --jobs N        Parallel jobs (default: 80% of CPU cores)
  -h, --help      Show this help
USAGE
}

configuration="release"
clean=0
cores=$(nproc)
jobs=$((cores * 8 / 10))
jobs=$((jobs > 0 ? jobs : 1))

while [[ $# -gt 0 ]]; do
    case "$1" in
        debug | release) configuration="$1" ;;
        --clean) clean=1 ;;
        --jobs)
            [[ $# -ge 2 && "$2" =~ ^[1-9][0-9]*$ ]] || { echo "--jobs needs a positive number" >&2; exit 1; }
            jobs="$2"
            shift
            ;;
        -h | --help) usage; exit 0 ;;
        *) echo "Unknown option: $1" >&2; usage >&2; exit 1 ;;
    esac

    shift
done

for tool in cmake ninja x86_64-w64-mingw32-g++; do
    command -v "$tool" >/dev/null || { echo "$tool was not found. Install it and try again." >&2; exit 1; }
done

projectDirectory="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
preset="windows-mingw-$configuration"
cacheDirectory="$projectDirectory/Output/Cache/$preset"

cd "$projectDirectory"

if [[ $clean -eq 1 ]]; then
    echo "Removing $cacheDirectory"
    rm -rf "$cacheDirectory"
fi

cmake --preset "$preset"
cmake --build --preset "$preset" --parallel "$jobs"

outputConfiguration="Release"
[[ "$configuration" == "debug" ]] && outputConfiguration="Debug"

echo
echo "Built $projectDirectory/Output/Windows/$outputConfiguration/SDKExample.dll"
