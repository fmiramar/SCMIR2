#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/Source/build"

echo "==> Configuring SCMIR2 C++17 executables..."
cmake -S "${ROOT_DIR}/Source" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Release "$@"

echo "==> Building executables..."
cmake --build "${BUILD_DIR}" --config Release --parallel

echo "==> Installing executables into scmirexec/..."
cmake --install "${BUILD_DIR}" --config Release

if [[ "$(uname -s)" == "Darwin" ]]; then
    echo "==> Ad-hoc signing macOS binaries..."
    codesign -s - --force "${ROOT_DIR}/scmirexec/macos/"*
fi

rm -rf "${BUILD_DIR}"
echo "==> Done! Binaries installed in ${ROOT_DIR}/scmirexec/"
