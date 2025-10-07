#!/bin/bash

# Test script for the Metro Map SAT Solver
# This script runs various test cases and validates the solver

echo "=== Metro Map Solver Test Suite ==="

# Make scripts executable
chmod +x compile.sh
chmod +x run_solver.sh
chmod +x run1.sh
chmod +x run2.sh

# Compile all components
echo "1. Compiling all components..."
if ! ./compile.sh; then
    echo "❌ Compilation failed!"
    exit 1
fi
echo "✅ Compilation successful"

# Check for available test cases
echo ""
echo "2. Available test cases:"
for file in *.city; do
    if [ -f "$file" ]; then
        basename=$(basename "$file" .city)
        echo "   - $basename"
    fi
done

# Test with the simple test case
if [ -f "test_simple.city" ]; then
    echo ""
    echo "3. Testing with test_simple..."
    echo "================================"
    ./run_solver.sh test_simple
    
    if [ $? -eq 0 ]; then
        echo ""
        echo "✅ Test passed successfully!"
    else
        echo ""
        echo "❌ Test failed!"
        exit 1
    fi
else
    echo ""
    echo "⚠️  No test_simple.city found. Skipping automatic test."
    echo "   You can run tests manually with: ./run_solver.sh <testcase>"
fi

echo ""
echo "=== Test Suite Complete ==="