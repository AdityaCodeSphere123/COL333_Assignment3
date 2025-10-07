#!/bin/bash

# Demo script showing how to use the Metro Map SAT Solver

echo "🚇 Metro Map SAT Solver Demo"
echo "============================="

echo ""
echo "📁 Current directory structure:"
ls -la *.cpp *.sh *.city 2>/dev/null | head -10

echo ""
echo "🔧 Step 1: Compilation"
echo "Running: ./compile.sh"
./compile.sh

echo ""
echo "📋 Step 2: Available test cases"
echo "Test cases found:"
for file in *.city; do
    if [ -f "$file" ]; then
        basename=$(basename "$file" .city)
        echo "  - $basename"
    fi
done

echo ""
echo "🚀 Step 3: Running integrated solver"
echo ""
echo "Usage examples:"
echo "  ./solver test_simple                 # Direct solver call"
echo "  ./run_solver.sh test_simple          # Complete pipeline with logging"
echo ""
echo "The solver will:"
echo "  1. Convert metro map problem to SAT (CNF format)"
echo "  2. Call MiniSat to solve the SAT problem"
echo "  3. Decode the solution back to metro paths"
echo ""
echo "📝 Note: Make sure MiniSat is installed:"
echo "  macOS: brew install minisat"
echo "  Ubuntu: sudo apt-get install minisat"
echo ""
echo "🎯 Try running: ./run_solver.sh test_simple"