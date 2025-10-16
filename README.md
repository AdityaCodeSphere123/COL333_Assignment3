# Metro Map Planning (SAT-based Optimization)

**Author:** Aditya Anand

This repository contains a complete implementation for solving the **Metro Map Planning** problem by formulating it as a Boolean Satisfiability (SAT) problem and using the **MiniSat** solver. It includes a SAT encoder, a SAT output decoder, and a python-based verification and visualization utility.

---

## Table of Contents
1. [Problem Statement](#problem-statement)
2. [Formulation as a SAT Problem](#formulation-as-a-sat-problem)
   - [Variables Map](#variables-map)
   - [CNF Constraints](#cnf-constraints)
3. [File Structure & Repository Layout](#file-structure--repository-layout)
4. [Compilation & Execution Workflow](#compilation--execution-workflow)
   - [Prerequisites](#prerequisites)
   - [Step 1: Compiling the C++ Source Files](#step-1-compiling-the-c-source-files)
   - [Step 2: Running the SAT Encoder](#step-2-running-the-sat-encoder)
   - [Step 3: Solving with MiniSat](#step-3-solving-with-minisat)
   - [Step 4: Running the SAT Decoder](#step-4-running-the-sat-decoder)
   - [Step 5: Validating & Visualizing the Solution](#step-5-validating--visualizing-the-solution)
5. [Input and Output Formats](#input-and-output-formats)
   - [Input Format (`.city`)](#input-format-city)
   - [Output Format (`.metromap`)](#output-format-metromap)
6. [Submission Guidelines](#submission-guidelines)

---

## Problem Statement

The goal of this assignment is to design routes for $K$ underground metro lines in a grid city of size $N \times M$. 
The grid is indexed such that $(0,0)$ represents the top-left cell, where the x-axis represents columns ($0$ to $N-1$) and the y-axis represents rows ($0$ to $M-1$).

Each metro line $k \in \{0, \dots, K-1\}$ is defined by a unique start point $s_k = (s_x, s_y)$ and end point $e_k = (e_x, e_y)$. We must find a path for each metro line subject to the following constraints:

1. **Cell Disjointness (No Overlaps):** There is at most 1 metro line under any grid cell.
2. **Terminal Routing:** Every metro line $k$ must begin exactly at $s_k$ and terminate exactly at $e_k$.
3. **Turn Limit:** Each metro line can make at most $J$ turns (where $J$ is a small integer, typically $1, 2,$ or $3$).
4. **Scenario 2 - Popular Cells (Additional Constraint):** A set of $P$ popular cells are specified. At least one metro line must pass through each of these popular cells.

---

## Formulation as a SAT Problem

We convert the routing problem into a Conjunctive Normal Form (CNF) formula. 

### Variables Map

Let $x \in \{0, \dots, N-1\}$ be the column coordinate, $y \in \{0, \dots, M-1\}$ be the row coordinate, $k \in \{0, \dots, K-1\}$ be the metro line index, $d \in \{0, 1, 2, 3\}$ be the outgoing direction ($\text{North}=0, \text{East}=1, \text{South}=2, \text{West}=3$), and $t \in \{0, \dots, J+1\}$ be the turn state.

We define two main families of boolean variables:

1. **Cell Action Variables:** 
   $$\text{CellVar}(x, y, k, d, t)$$
   This variable is **true** if metro line $k$ occupies cell $(x, y)$, heading in direction $d$, having made exactly $t$ turns so far.
   * Total number of variables in this family: $K \times N \times M \times 4 \times (J + 2)$
   * In C++ source code [encoder.cpp](encoder.cpp), this is mapped to a 1-indexed identifier using [MetroSATEncoder::getCellVar()](encoder.cpp#L135-L140).

2. **Terminal State Variables:**
   $$\text{TerminalVar}(k, t)$$
   This variable is **true** if metro line $k$ successfully reaches its destination having made exactly $t$ turns.
   * Total number of variables in this family: $K \times (J + 2)$
   * Map function: [MetroSATEncoder::getTerminalVar()](encoder.cpp#L143-L146).

---

### CNF Constraints

The C++ SAT encoder enforces the following logical constraints using CNF clauses:

#### 1. Cell Occupancy Constraints (Disjointness)
To guarantee that no two metro lines overlap, each grid cell $(x,y)$ (excluding end points of metro lines, which are handled separately) can be occupied by at most one combination of line $k$, direction $d$, and turn $t$:
$$\sum_{k=0}^{K-1} \sum_{d=0}^{3} \sum_{t=0}^{J} \text{CellVar}(x, y, k, d, t) \le 1$$
This is translated to CNF using an *At-Most-One (AMO)* sequential counter encoding. See [MetroSATEncoder::addCellOccupancyConstraints()](encoder.cpp#L201-L217).

#### 2. Start Point Constraints
For each line $k$ starting at $s_k = (sx, sy)$:
* The path must start with exactly one outgoing direction at turn state $t=0$:
  $$\sum_{d \in \text{ValidDirs}} \text{CellVar}(sx, sy, k, d, 0) = 1$$
* It cannot occupy the start cell at any turn state $t > 0$:
  $$\forall d, \forall t > 0: \neg \text{CellVar}(sx, sy, k, d, t)$$
* No other line $k' \neq k$ can enter $(sx, sy)$.
* Ref: [MetroSATEncoder::addStartPointConstraints()](encoder.cpp#L220-L254).

#### 3. End Point Constraints
For each line $k$ ending at $e_k = (ex, ey)$:
* Exactly one incoming direction from adjacent cells must point to $e_k$:
  $$\sum_{\text{incoming cells } (x,y)} \text{CellVar}(x, y, k, d_{\text{in}}, t) = 1$$
* If an incoming cell is active, the corresponding terminal variable for line $k$ at turn state $t$ must be activated:
  $$\text{CellVar}(x, y, k, d_{\text{in}}, t) \implies \text{TerminalVar}(k, t)$$
  Equivalent CNF clause: $\neg \text{CellVar}(x, y, k, d_{\text{in}}, t) \lor \text{TerminalVar}(k, t)$.
* No other line $k' \neq k$ can enter $(ex, ey)$.
* Ref: [MetroSATEncoder::addEndPointConstraints()](encoder.cpp#L257-L305).

#### 4. Boundary Constraints
Paths are restricted from going out of bounds. Any variable representing a direction going outside the grid boundaries is forced to false:
$$\forall y \in [0, M-1]: \neg \text{CellVar}(0, y, k, 3, t) \quad (\text{cannot go West from col } 0)$$
$$\forall y \in [0, M-1]: \neg \text{CellVar}(N-1, y, k, 1, t) \quad (\text{cannot go East from col } N-1)$$
$$\forall x \in [0, N-1]: \neg \text{CellVar}(x, 0, k, 0, t) \quad (\text{cannot go North from row } 0)$$
$$\forall x \in [0, N-1]: \neg \text{CellVar}(x, M-1, k, 2, t) \quad (\text{cannot go South from row } M-1)$$
* Ref: [MetroSATEncoder::addBoundaryConstraints()](encoder.cpp#L334-L378).

#### 5. Path Continuity & Propagation
To build continuous paths, cell activities must propagate forward and have valid predecessors:
* **Forward Propagation:** If line $k$ is active at cell $(x, y)$ in direction $d$ at turn state $t$, it must continue into the next cell $(x', y') = (x, y) + \vec{d}$.
  * If it continues straight (direction $d$), the turn count remains $t$.
  * If it turns (perpendicular direction $d' \perp d$), the turn count becomes $t+1$ (allowed only if $t < J$).
  $$\text{CellVar}(x, y, k, d, t) \implies \text{CellVar}(x', y', k, d, t) \lor \bigvee_{d' \perp d} \text{CellVar}(x', y', k, d', t+1)$$
  * Ref: [MetroSATEncoder::addForwardPropagation()](encoder.cpp#L404-L484).
* **Backward Requirement:** Unless $(x,y)$ is the start cell $s_k$, if a cell action variable is active, there must be a valid predecessor cell that pointed into it:
  * Either a predecessor continuing straight: $\text{CellVar}(x - \vec{d}_x, y - \vec{d}_y, k, d, t)$
  * Or a predecessor turning: $\text{CellVar}(x - \vec{d}_x, y - \vec{d}_y, k, d', t-1)$
  $$\text{CellVar}(x, y, k, d, t) \implies \text{CellVar}(x - \vec{d}_x, y - \vec{d}_y, k, d, t) \lor \bigvee_{d' \perp d} \text{CellVar}(x - \vec{d}_x, y - \vec{d}_y, k, d', t-1)$$
  * Ref: [MetroSATEncoder::addBackwardRequirement()](encoder.cpp#L487-L596).

#### 6. Terminal State Variable Constraints
* Exactly one terminal turn state must be activated for each line:
  $$\sum_{t=0}^{J} \text{TerminalVar}(k, t) = 1$$
* The invalid terminal state corresponding to $t = J+1$ turns must be false:
  $$\neg \text{TerminalVar}(k, J+1)$$
* Ref: [MetroSATEncoder::addTerminalVariableConstraints()](encoder.cpp#L599-L624).

#### 7. Popular Cell Constraints (Scenario 2)
For each popular station cell $(p_x, p_y)$, at least one line $k$ must pass through it:
$$\bigvee_{k=0}^{K-1} \sum_{d=0}^{3} \sum_{t=0}^{J} \text{CellVar}(p_x, p_y, k, d, t)$$
* Ref: [MetroSATEncoder::addPopularCellConstraints()](encoder.cpp#L627-L644).

---

## File Structure & Repository Layout

* **[encoder.cpp](encoder.cpp):** C++ source code that reads `.city` inputs and writes SAT constraints to `.satinput`.
* **[decoder.cpp](decoder.cpp):** C++ source code that maps SAT output variables back to a coordinate path and generates the `.metromap` result.
* **[checker.py](checker.py):** Python script that validates output correctness (checking bounds, turn counts, collisions, popular cell visits) and generates visual grid plots.
* **[compile.sh](compile.sh):** Compilation script for building the `encoder` and `decoder` binaries.
* **[run1.sh](run1.sh):** Wrapper script to run the encoder.
* **[run2.sh](run2.sh):** Wrapper script to run the decoder.
* **`*.city` files:** Test cases containing city grids, metro line terminal pairs, and popular cells (e.g. [tc1.city](tc1.city) and [tc2.city](tc2.city)).

---

## Compilation & Execution Workflow

### Prerequisites
Make sure you have:
1. A C++ compiler (supporting standard C++11, e.g., `g++` 4.8.1 or newer).
2. `MiniSat` installed and available in your environment path.
3. Python 3 (with `matplotlib` and `numpy` installed if visualization is desired).

### Step 1: Compiling the C++ Source Files
Compile the encoder and decoder binaries using the compile script:
```bash
./compile.sh
```

### Step 2: Running the SAT Encoder
Encode the problem specified in a `.city` file (e.g. `tc1.city`):
```bash
./run1.sh tc1
```
This generates a `tc1.satinput` containing the DIMACS CNF variables and clauses.

### Step 3: Solving with MiniSat
Execute MiniSat using the generated input file:
```bash
minisat tc1.satinput tc1.satoutput
```
This writes the variable assignments to `tc1.satoutput` (starting with `SAT` or `UNSAT`).

### Step 4: Running the SAT Decoder
Decode the assignments to reconstruct the metro paths:
```bash
./run2.sh tc1
```
This reads `tc1.satoutput` and produces `tc1.metromap`.

### Step 5: Validating & Visualizing the Solution
Run the validator script to check if the generated path conforms to all constraints and plot the solution:
```bash
python checker.py tc1
```
This will:
* Output verification results (`PASS` or `FAIL`).
* Save a visualization of the metro map grid to `tc1.png`.

---

## Input and Output Formats

### Input Format (`.city`)
The input is structured as follows:

* **Scenario 1:**
  ```text
  1
  <N> <M> <K> <J>
  <start_x_0> <start_y_0> <end_x_0> <end_y_0>
  ...
  <start_x_k> <start_y_k> <end_x_k> <end_y_k>
  ```

* **Scenario 2:**
  ```text
  2
  <N> <M> <K> <J> <P>
  <start_x_0> <start_y_0> <end_x_0> <end_y_0>
  ...
  <start_x_k> <start_y_k> <end_x_k> <end_y_k>
  <pop_x_0> <pop_y_0> ... <pop_x_p> <pop_y_p>
  ```

### Output Format (`.metromap`)
If the problem is **satisfiable**, the output file contains $K$ lines corresponding to each path (with coordinates reconstructed into directional moves):
```text
R R R R R D D 0
R R D D 0
```
* Directions are represented as: `R` (Right/East), `L` (Left/West), `U` (Up/North), `D` (Down/South).
* Each line's path ends with `0`.
* If the problem is **unsatisfiable**, the output contains a single line with `0`.

---

## Submission Guidelines

For submission, package the directory as a `.zip` file:
* **Format:** `<EntryNo>.zip` (or `<EntryNo1>_<EntryNo2>.zip` for teams).
* **Included Files:**
  * `compile.sh`
  * `run1.sh`
  * `run2.sh`
  * `writeup.txt` (a text file with the compiler indicator, honor code, and collaborative credits).
