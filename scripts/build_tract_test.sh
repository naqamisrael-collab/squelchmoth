#!/bin/bash
# The voice engine's own test: builds in about two seconds, no app needed.
set -e
mkdir -p /tmp/spectra_build
g++ -O2 -std=c++20 -o /tmp/spectra_build/tract_test "$(dirname "$0")/../tests/tract_test.cpp"
echo /tmp/spectra_build/tract_test
