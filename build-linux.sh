#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build-linux --parallel "${JOBS:-2}"
ctest --test-dir build-linux --output-on-failure
python3 -m unittest test_clock test_mint_profile -q
cpack --config build-linux/CPackConfig.cmake -G DEB -B build-linux
echo "Package:"
ls -1 build-linux/*.deb
