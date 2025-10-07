#!/bin/bash

# Comprehensive Metro Map Solver Script
# This script compiles all components and runs the complete SAT-based metro map solver.
# 
# Usage: ./run_solver.sh <testcase_name>
# Example: ./run_solver.sh test_simple

echo "=== Metro Map SAT Solver ==="
echo "Author: COL333 Assignment 3"
echo "================================"

if [ -z "$1" ]; then
  echo "Usage: $0 <testcase_name>"
  echo "Example: $0 test_simple"
  exit 1
fi

TESTCASE=$1

echo "Processing testcase: $TESTCASE"

# Step 1: Compile all components
echo ""
echo "[Compilation] Compiling all components..."
if ! ./compile.sh; then
    echo "Error: Compilation failed!"
    exit 1
fi
echo "✓ All components compiled successfully"

# Step 2: Check if testcase file exists
if [ ! -f "${TESTCASE}.city" ]; then
    echo "Error: Testcase file '${TESTCASE}.city' not found!"
    echo "Available .city files:"
    ls -1 *.city 2>/dev/null || echo "No .city files found"
    exit 1
fi

# Step 3: Run the integrated solver
echo ""
echo "[Solver] Running integrated SAT solver..."
./solver $TESTCASE

SOLVER_EXIT_CODE=$?

if [ $SOLVER_EXIT_CODE -eq 0 ]; then
    echo ""
    echo "=== SUCCESS ==="
    echo "Metro map generated successfully!"
    
    if [ -f "${TESTCASE}.metromap" ]; then
        echo ""
        echo "Generated files:"
        echo "- ${TESTCASE}.satinput (SAT problem in CNF format)"
        echo "- ${TESTCASE}.satoutput (MiniSat solver output)"
        echo "- ${TESTCASE}.metromap (Final metro map solution)"
    fi
else
    echo ""
    echo "=== FAILED ==="
    echo "Solver failed with exit code: $SOLVER_EXIT_CODE"
    exit $SOLVER_EXIT_CODE
fi