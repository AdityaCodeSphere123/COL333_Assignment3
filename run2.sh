#!/bin/bash

# This script runs the SAT output decoder.
# It takes a test case name as an argument (e.g., 'test1'),
# reads the 'test1.city' and 'test1.satoutput' files,
# and produces the final 'test1.metromap' file.

# Usage: ./run2.sh <testcase_name>

if [ -z "$1" ]; then
  echo "Usage: $0 <testcase_name>"
  exit 1
fi

TESTCASE=$1

# Execute the decoder
./decoder $TESTCASE
