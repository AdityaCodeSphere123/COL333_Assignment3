#!/bin/bash

# This script runs the SAT encoder.
# It takes a test case name as an argument (e.g., 'test1'),
# reads the corresponding 'test1.city' file,
# and generates a 'test1.satinput' file for the MiniSat solver.

# Usage: ./run1.sh <testcase_name>

if [ -z "$1" ]; then
  echo "Usage: $0 <testcase_name>"
  exit 1
fi

TESTCASE=$1

# Execute the encoder
./encoder $TESTCASE
