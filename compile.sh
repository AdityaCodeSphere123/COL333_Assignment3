#!/bin/bash

# Compile the C++ files with g++ 4.8.1 compatible flags
g++ -std=c++11 -o encoder encoder.cpp
g++ -std=c++11 -o decoder decoder.cpp

if [ $? -ne 0 ]; then
    echo "Compilation failed"
    exit 1
fi

echo "Compilation successful"