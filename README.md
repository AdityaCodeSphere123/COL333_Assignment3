# Metro Map SAT Solver

This project implements a SAT-based solution for metro map planning using MiniSat solver.

## Files Structure

- `main.cpp` - Dynamic programming solution (separate problem)
- `encoder.cpp` - Converts metro map problem to SAT (CNF format)
- `decoder.cpp` - Converts SAT solution back to metro map paths
- `solver.cpp` - **NEW**: Integrated solver that orchestrates the entire pipeline
- `compile.sh` - Compiles all components
- `run_solver.sh` - **NEW**: Complete pipeline runner
- `test_solver.sh` - **NEW**: Test suite for validation

## Prerequisites

1. **C++ Compiler**: g++ with C++11 support
2. **MiniSat Solver**: Required for SAT solving

### Installing MiniSat

**On macOS:**
```bash
brew install minisat
```

**On Ubuntu/Debian:**
```bash
sudo apt-get install minisat
```

**On other systems:**
- Download from: http://minisat.se/
- Or build from source

## Usage

### Quick Start
```bash
# Make scripts executable and run test
chmod +x test_solver.sh
./test_solver.sh
```

### Manual Usage
```bash
# 1. Compile all components
./compile.sh

# 2. Run solver on a testcase
./run_solver.sh test_simple

# Or run individual steps:
./encoder test_simple        # Generates test_simple.satinput
minisat test_simple.satinput test_simple.satoutput
./decoder test_simple        # Generates test_simple.metromap
```

## Input Format (.city files)

```
<scenario>
<N> <M> <K> <J>
<start_x1> <start_y1> <end_x1> <end_y1>
<start_x2> <start_y2> <end_x2> <end_y2>
...
[Popular cells for scenario 2]
```

Where:
- `scenario`: Problem variant (1 or 2)
- `N, M`: Grid dimensions
- `K`: Number of metro lines
- `J`: Maximum turns per line
- Start/end coordinates for each metro line

## Output Files

- `<testcase>.satinput`: SAT problem in CNF format
- `<testcase>.satoutput`: MiniSat solver output
- `<testcase>.metromap`: Final solution with metro line paths

## Example

```bash
./run_solver.sh test_simple
```

This will:
1. Read `test_simple.city`
2. Generate SAT constraints
3. Solve using MiniSat
4. Decode solution to `test_simple.metromap`

## Troubleshooting

1. **MiniSat not found**: Install MiniSat as described above
2. **Compilation errors**: Ensure g++ supports C++11
3. **UNSAT result**: The problem has no valid solution with given constraints
4. **Permission denied**: Run `chmod +x *.sh` to make scripts executable

## Algorithm Overview

1. **Encoder**: Converts metro map constraints to Boolean satisfiability (SAT)
2. **MiniSat**: Solves the SAT problem to find variable assignments
3. **Decoder**: Reconstructs metro paths from SAT solution

The solver handles:
- Path connectivity constraints
- Turn limitations
- Grid boundary constraints
- Popular cell requirements (scenario 2)