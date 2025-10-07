#!/bin/bash

# This script compiles the C++ source files for the metro map planner.
# It creates two executables: 'encoder' and 'decoder'.

echo "Compiling encoder.cpp..."
g++ -std=c++11 -o encoder encoder.cpp

echo "Compiling decoder.cpp..."
g++ -std=c++11 -o decoder decoder.cpp

echo "Compiling solver.cpp..."
g++ -std=c++11 -o solver solver.cpp

echo "Compilation finished."
