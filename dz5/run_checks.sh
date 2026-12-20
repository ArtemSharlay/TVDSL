#!/bin/bash
set -euo pipefail

echo "Generating Promela verifier..."
spin -a peterson.pml

echo "Compiling verifier..."
gcc -O2 -o pan pan.c

for property in p_mutex p0_flag p1_flag p0_response p1_response
do
    echo ""
    echo "========================================"
    echo "===== $property ====="
    echo "========================================"

    ./pan -a -N "$property" -f
done
