#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <algorithm>
#include <memory>
#include <set>

class MetroSATEncoder {
private:
    // Problem parameters
    int gridWidth;      // N columns
    int gridHeight;     // M rows  
    int numLines;       // K metro lines
    int maxTurns;       // J max turns per line
    int problemType;    // 1 or 2 (basic or with popular cells)
    
    // Variable counter for SAT encoding
    int variableCounter;
    
    // Grid representation: -1 = normal, 0 = start, 1 = end
    std::vector<std::vector<int>> gridMap;
    
    // Metro line data
    struct Railway {
        int startX, startY;
        int endX, endY;
    };
    std::vector<Railway> railways;
    
    // Popular cells for problem type 2
    std::vector<std::pair<int, int>> popularCells;
    
    // CNF clauses storage
    std::vector<std::vector<int>> cnfClauses;
    
    // Direction encoding: 0=North, 1=East, 2=South, 3=West
    enum Direction { NORTH = 0, EAST = 1, SOUTH = 2, WEST = 3 };
    
public:
    MetroSATEncoder() : variableCounter(0) {}
    
    // Read input from file
    bool loadProblem(const std::string& filename) {
        std::ifstream input(filename);
        if (!input.is_open()) return false;
        
        input >> problemType >> gridWidth >> gridHeight >> numLines >> maxTurns;
        
        // Initialize grid
        gridMap.assign(gridHeight, std::vector<int>(gridWidth, -1));
        railways.resize(numLines);
        
        // Read metro lines
        for (int i = 0; i < numLines; ++i) {
            input >> railways[i].startX >> railways[i].startY;
            input >> railways[i].endX >> railways[i].endY;
            
            gridMap[railways[i].startY][railways[i].startX] = 0;  // Mark start
            gridMap[railways[i].endY][railways[i].endX] = 1;      // Mark end
        }
        
        // Read popular cells if problem type 2
        if (problemType == 2) {
            int numPopular;
            input >> numPopular;
            popularCells.resize(numPopular);
            for (int i = 0; i < numPopular; ++i) {
                input >> popularCells[i].first >> popularCells[i].second;
            }
        }
        
        input.close();
        return true;
    }
    
    // Generate SAT encoding
    void generateSAT() {
        // Reserve initial variable space
        variableCounter = calculateMaxVariable();
        
        // Add all constraints
        addCellOccupancyConstraints();
        addStartPointConstraints();
        addEndPointConstraints();
        addBoundaryConstraints();
        addPathContinuityConstraints();
        addTerminalVariableConstraints();
        
        if (problemType == 2) {
            addPopularCellConstraints();
        }
    }
    
    // Output SAT formula to file
    void writeSAT(const std::string& outputFile) {
        std::ofstream output(outputFile);
        
        // Write header
        output << "p cnf " << variableCounter << " " << cnfClauses.size() << std::endl;
        
        // Write clauses
        for (const auto& clause : cnfClauses) {
            for (int lit : clause) {
                output << lit << " ";
            }
            output << "0\n";
        }
        
        output.close();
    }
    
private:
    // Variable encoding for cell (x,y) with line k, direction d, turn t
    int getCellVar(int x, int y, int line, int dir, int turn) {
        return 1 + (line * gridHeight * gridWidth * 4 * (maxTurns + 2)) +
               (x * gridHeight * 4 * (maxTurns + 2)) +
               (y * 4 * (maxTurns + 2)) +
               (dir * (maxTurns + 2)) + turn;
    }
    
    // Variable for terminal state of line k at turn t
    int getTerminalVar(int line, int turn) {
        int base = numLines * gridHeight * gridWidth * 4 * (maxTurns + 2);
        return 1 + base + (line * (maxTurns + 2)) + turn;
    }
    
    // Calculate maximum variable needed
    int calculateMaxVariable() {
        return getTerminalVar(numLines - 1, maxTurns + 1) + 100; // Extra buffer
    }
    
    // Get next available variable for auxiliary variables
    int getNextVar() {
        return ++variableCounter;
    }
    
    // Add at-most-one constraint using sequential counter encoding
    void addAtMostOne(const std::vector<int>& vars) {
        if (vars.size() <= 1) return;
        
        if (vars.size() == 2) {
            cnfClauses.push_back({-vars[0], -vars[1]});
            return;
        }
        
        // Sequential counter encoding for efficiency
        std::vector<int> auxVars;
        for (size_t i = 0; i < vars.size() - 1; ++i) {
            auxVars.push_back(getNextVar());
        }
        
        // First variable implies first auxiliary
        cnfClauses.push_back({-vars[0], auxVars[0]});
        
        // Middle variables
        for (size_t i = 1; i < vars.size() - 1; ++i) {
            cnfClauses.push_back({-vars[i], auxVars[i]});
            cnfClauses.push_back({-auxVars[i-1], auxVars[i]});
            cnfClauses.push_back({-vars[i], -auxVars[i-1]});
        }
        
        // Last variable
        cnfClauses.push_back({-vars.back(), -auxVars.back()});
    }
    
    // Add at-least-one constraint
    void addAtLeastOne(const std::vector<int>& vars) {
        if (!vars.empty()) {
            cnfClauses.push_back(vars);
        }
    }
    
    // Add exactly-one constraint
    void addExactlyOne(const std::vector<int>& vars) {
        addAtLeastOne(vars);
        addAtMostOne(vars);
    }
    
    // Each cell can have at most one metro line passing through
    void addCellOccupancyConstraints() {
        for (int x = 0; x < gridWidth; ++x) {
            for (int y = 0; y < gridHeight; ++y) {
                if (gridMap[y][x] == 1) continue; // Skip end cells
                
                std::vector<int> cellVars;
                for (int line = 0; line < numLines; ++line) {
                    for (int dir = 0; dir < 4; ++dir) {
                        for (int turn = 0; turn <= maxTurns; ++turn) {
                            cellVars.push_back(getCellVar(x, y, line, dir, turn));
                        }
                    }
                }
                addAtMostOne(cellVars);
            }
        }
    }
    
    // Start point must have exactly one outgoing arrow at turn 0
    void addStartPointConstraints() {
        for (int line = 0; line < numLines; ++line) {
            int sx = railways[line].startX;
            int sy = railways[line].startY;
            
            std::vector<int> startVars;
            
            // Check all valid directions from start
            if (sx + 1 < gridWidth && gridMap[sy][sx + 1] != 1) {
                startVars.push_back(getCellVar(sx, sy, line, EAST, 0));
            }
            if (sx - 1 >= 0 && gridMap[sy][sx - 1] != 1) {
                startVars.push_back(getCellVar(sx, sy, line, WEST, 0));
            }
            if (sy + 1 < gridHeight && gridMap[sy + 1][sx] != 1) {
                startVars.push_back(getCellVar(sx, sy, line, SOUTH, 0));
            }
            if (sy - 1 >= 0 && gridMap[sy - 1][sx] != 1) {
                startVars.push_back(getCellVar(sx, sy, line, NORTH, 0));
            }
            
            addExactlyOne(startVars);
            
            // No arrows at start cell for turn > 0
            for (int turn = 1; turn <= maxTurns; ++turn) {
                for (int dir = 0; dir < 4; ++dir) {
                    cnfClauses.push_back({-getCellVar(sx, sy, line, dir, turn)});
                }
            }
            
            // No other line can enter the start cell
            preventEntryToCell(sx, sy, -1);
        }
    }
    
    // End point must have exactly one incoming arrow
    void addEndPointConstraints() {
        for (int line = 0; line < numLines; ++line) {
            int ex = railways[line].endX;
            int ey = railways[line].endY;
            
            std::vector<int> incomingVars;
            
            for (int turn = 0; turn <= maxTurns; ++turn) {
                // Check all adjacent cells that can point to end
                if (ex > 0 && gridMap[ey][ex - 1] != 1) {
                    incomingVars.push_back(getCellVar(ex - 1, ey, line, EAST, turn));
                }
                if (ex < gridWidth - 1 && gridMap[ey][ex + 1] != 1) {
                    incomingVars.push_back(getCellVar(ex + 1, ey, line, WEST, turn));
                }
                if (ey > 0 && gridMap[ey - 1][ex] != 1) {
                    incomingVars.push_back(getCellVar(ex, ey - 1, line, SOUTH, turn));
                }
                if (ey < gridHeight - 1 && gridMap[ey + 1][ex] != 1) {
                    incomingVars.push_back(getCellVar(ex, ey + 1, line, NORTH, turn));
                }
            }
            
            addExactlyOne(incomingVars);
            
            // Link incoming arrows to terminal variables
            for (int turn = 0; turn <= maxTurns; ++turn) {
                if (ex > 0 && gridMap[ey][ex - 1] != 1) {
                    cnfClauses.push_back({-getCellVar(ex - 1, ey, line, EAST, turn), 
                                         getTerminalVar(line, turn)});
                }
                if (ex < gridWidth - 1 && gridMap[ey][ex + 1] != 1) {
                    cnfClauses.push_back({-getCellVar(ex + 1, ey, line, WEST, turn), 
                                         getTerminalVar(line, turn)});
                }
                if (ey > 0 && gridMap[ey - 1][ex] != 1) {
                    cnfClauses.push_back({-getCellVar(ex, ey - 1, line, SOUTH, turn), 
                                         getTerminalVar(line, turn)});
                }
                if (ey < gridHeight - 1 && gridMap[ey + 1][ex] != 1) {
                    cnfClauses.push_back({-getCellVar(ex, ey + 1, line, NORTH, turn), 
                                         getTerminalVar(line, turn)});
                }
            }
            
            // No other lines can enter this end cell
            preventEntryToCell(ex, ey, line);
        }
    }
    
    // Prevent entry to a specific cell (except for allowed line)
    void preventEntryToCell(int x, int y, int allowedLine) {
        for (int line = 0; line < numLines; ++line) {
            if (line == allowedLine) continue;
            
            for (int turn = 0; turn <= maxTurns; ++turn) {
                if (x > 0 && gridMap[y][x - 1] != 1) {
                    cnfClauses.push_back({-getCellVar(x - 1, y, line, EAST, turn)});
                }
                if (x < gridWidth - 1 && gridMap[y][x + 1] != 1) {
                    cnfClauses.push_back({-getCellVar(x + 1, y, line, WEST, turn)});
                }
                if (y > 0 && gridMap[y - 1][x] != 1) {
                    cnfClauses.push_back({-getCellVar(x, y - 1, line, SOUTH, turn)});
                }
                if (y < gridHeight - 1 && gridMap[y + 1][x] != 1) {
                    cnfClauses.push_back({-getCellVar(x, y + 1, line, NORTH, turn)});
                }
            }
        }
    }
    
    // Boundary constraints - no arrows pointing outside grid
    void addBoundaryConstraints() {
        // Left boundary
        for (int y = 0; y < gridHeight; ++y) {
            if (gridMap[y][0] == 1) continue;
            for (int line = 0; line < numLines; ++line) {
                for (int turn = 0; turn <= maxTurns; ++turn) {
                    cnfClauses.push_back({-getCellVar(0, y, line, WEST, turn)});
                }
            }
        }
        
        // Right boundary
        for (int y = 0; y < gridHeight; ++y) {
            if (gridMap[y][gridWidth - 1] == 1) continue;
            for (int line = 0; line < numLines; ++line) {
                for (int turn = 0; turn <= maxTurns; ++turn) {
                    cnfClauses.push_back({-getCellVar(gridWidth - 1, y, line, EAST, turn)});
                }
            }
        }
        
        // Top boundary
        for (int x = 0; x < gridWidth; ++x) {
            if (gridMap[0][x] == 1) continue;
            for (int line = 0; line < numLines; ++line) {
                for (int turn = 0; turn <= maxTurns; ++turn) {
                    cnfClauses.push_back({-getCellVar(x, 0, line, NORTH, turn)});
                }
            }
        }
        
        // Bottom boundary
        for (int x = 0; x < gridWidth; ++x) {
            if (gridMap[gridHeight - 1][x] == 1) continue;
            for (int line = 0; line < numLines; ++line) {
                for (int turn = 0; turn <= maxTurns; ++turn) {
                    cnfClauses.push_back({-getCellVar(x, gridHeight - 1, line, SOUTH, turn)});
                }
            }
        }
    }
    
    // Path continuity constraints
    void addPathContinuityConstraints() {
        for (int line = 0; line < numLines; ++line) {
            for (int turn = 0; turn <= maxTurns; ++turn) {
                for (int x = 0; x < gridWidth; ++x) {
                    for (int y = 0; y < gridHeight; ++y) {
                        if (gridMap[y][x] == 1) continue;
                        
                        bool isStart = (x == railways[line].startX && y == railways[line].startY);
                        
                        // Forward propagation
                        addForwardPropagation(x, y, line, turn);
                        
                        // Backward requirement (except for start cells)
                        if (!isStart) {
                            addBackwardRequirement(x, y, line, turn);
                        }
                    }
                }
            }
        }
    }
    
    // Forward propagation - if arrow at (x,y), must continue
    void addForwardPropagation(int x, int y, int line, int turn) {
        // EAST arrow
        if (x < gridWidth - 1 && gridMap[y][x + 1] != 1) {
            std::vector<int> nextOptions;
            nextOptions.push_back(getCellVar(x + 1, y, line, EAST, turn));
            if (turn < maxTurns) {
                nextOptions.push_back(getCellVar(x + 1, y, line, NORTH, turn + 1));
                nextOptions.push_back(getCellVar(x + 1, y, line, SOUTH, turn + 1));
            }
            if (!nextOptions.empty()) {
                nextOptions.insert(nextOptions.begin(), -getCellVar(x, y, line, EAST, turn));
                cnfClauses.push_back(nextOptions);
            }
        }
        
        // WEST arrow
        if (x > 0 && gridMap[y][x - 1] != 1) {
            std::vector<int> nextOptions;
            nextOptions.push_back(getCellVar(x - 1, y, line, WEST, turn));
            if (turn < maxTurns) {
                nextOptions.push_back(getCellVar(x - 1, y, line, NORTH, turn + 1));
                nextOptions.push_back(getCellVar(x - 1, y, line, SOUTH, turn + 1));
            }
            if (!nextOptions.empty()) {
                nextOptions.insert(nextOptions.begin(), -getCellVar(x, y, line, WEST, turn));
                cnfClauses.push_back(nextOptions);
            }
        }
        
        // NORTH arrow
        if (y > 0 && gridMap[y - 1][x] != 1) {
            std::vector<int> nextOptions;
            nextOptions.push_back(getCellVar(x, y - 1, line, NORTH, turn));
            if (turn < maxTurns) {
                nextOptions.push_back(getCellVar(x, y - 1, line, EAST, turn + 1));
                nextOptions.push_back(getCellVar(x, y - 1, line, WEST, turn + 1));
            }
            if (!nextOptions.empty()) {
                nextOptions.insert(nextOptions.begin(), -getCellVar(x, y, line, NORTH, turn));
                cnfClauses.push_back(nextOptions);
            }
        }
        
        // SOUTH arrow
        if (y < gridHeight - 1 && gridMap[y + 1][x] != 1) {
            std::vector<int> nextOptions;
            nextOptions.push_back(getCellVar(x, y + 1, line, SOUTH, turn));
            if (turn < maxTurns) {
                nextOptions.push_back(getCellVar(x, y + 1, line, EAST, turn + 1));
                nextOptions.push_back(getCellVar(x, y + 1, line, WEST, turn + 1));
            }
            if (!nextOptions.empty()) {
                nextOptions.insert(nextOptions.begin(), -getCellVar(x, y, line, SOUTH, turn));
                cnfClauses.push_back(nextOptions);
            }
        }
    }
    
    // Backward requirement - arrow must come from somewhere
    void addBackwardRequirement(int x, int y, int line, int turn) {
        // For EAST arrow at (x,y)
        {
            std::vector<int> sources;
            if (x > 0 && gridMap[y][x - 1] != 1) {
                sources.push_back(getCellVar(x - 1, y, line, EAST, turn));
            }
            if (turn > 0) {
                if (y > 0 && gridMap[y - 1][x] != 1) {
                    sources.push_back(getCellVar(x, y - 1, line, SOUTH, turn - 1));
                }
                if (y < gridHeight - 1 && gridMap[y + 1][x] != 1) {
                    sources.push_back(getCellVar(x, y + 1, line, NORTH, turn - 1));
                }
            }
            if (!sources.empty()) {
                sources.insert(sources.begin(), -getCellVar(x, y, line, EAST, turn));
                cnfClauses.push_back(sources);
            } else {
                cnfClauses.push_back({-getCellVar(x, y, line, EAST, turn)});
            }
        }
        
        // For WEST arrow at (x,y)
        {
            std::vector<int> sources;
            if (x < gridWidth - 1 && gridMap[y][x + 1] != 1) {
                sources.push_back(getCellVar(x + 1, y, line, WEST, turn));
            }
            if (turn > 0) {
                if (y > 0 && gridMap[y - 1][x] != 1) {
                    sources.push_back(getCellVar(x, y - 1, line, SOUTH, turn - 1));
                }
                if (y < gridHeight - 1 && gridMap[y + 1][x] != 1) {
                    sources.push_back(getCellVar(x, y + 1, line, NORTH, turn - 1));
                }
            }
            if (!sources.empty()) {
                sources.insert(sources.begin(), -getCellVar(x, y, line, WEST, turn));
                cnfClauses.push_back(sources);
            } else {
                cnfClauses.push_back({-getCellVar(x, y, line, WEST, turn)});
            }
        }
        
        // For NORTH arrow at (x,y)
        {
            std::vector<int> sources;
            if (y < gridHeight - 1 && gridMap[y + 1][x] != 1) {
                sources.push_back(getCellVar(x, y + 1, line, NORTH, turn));
            }
            if (turn > 0) {
                if (x > 0 && gridMap[y][x - 1] != 1) {
                    sources.push_back(getCellVar(x - 1, y, line, EAST, turn - 1));
                }
                if (x < gridWidth - 1 && gridMap[y][x + 1] != 1) {
                    sources.push_back(getCellVar(x + 1, y, line, WEST, turn - 1));
                }
            }
            if (!sources.empty()) {
                sources.insert(sources.begin(), -getCellVar(x, y, line, NORTH, turn));
                cnfClauses.push_back(sources);
            } else {
                cnfClauses.push_back({-getCellVar(x, y, line, NORTH, turn)});
            }
        }
        
        // For SOUTH arrow at (x,y)
        {
            std::vector<int> sources;
            if (y > 0 && gridMap[y - 1][x] != 1) {
                sources.push_back(getCellVar(x, y - 1, line, SOUTH, turn));
            }
            if (turn > 0) {
                if (x > 0 && gridMap[y][x - 1] != 1) {
                    sources.push_back(getCellVar(x - 1, y, line, EAST, turn - 1));
                }
                if (x < gridWidth - 1 && gridMap[y][x + 1] != 1) {
                    sources.push_back(getCellVar(x + 1, y, line, WEST, turn - 1));
                }
            }
            if (!sources.empty()) {
                sources.insert(sources.begin(), -getCellVar(x, y, line, SOUTH, turn));
                cnfClauses.push_back(sources);
            } else {
                cnfClauses.push_back({-getCellVar(x, y, line, SOUTH, turn)});
            }
        }
    }
    
    // Terminal variable constraints
    void addTerminalVariableConstraints() {
        for (int line = 0; line < numLines; ++line) {
            std::vector<int> termVars;
            for (int turn = 0; turn <= maxTurns; ++turn) {
                termVars.push_back(getTerminalVar(line, turn));
            }
            addExactlyOne(termVars);
            
            // No invalid terminal state
            cnfClauses.push_back({-getTerminalVar(line, maxTurns + 1)});
        }
        
        // No arrows on normal cells at invalid turn
        for (int x = 0; x < gridWidth; ++x) {
            for (int y = 0; y < gridHeight; ++y) {
                if (gridMap[y][x] == 1) continue;
                for (int line = 0; line < numLines; ++line) {
                    for (int dir = 0; dir < 4; ++dir) {
                        cnfClauses.push_back({-getCellVar(x, y, line, dir, maxTurns + 1)});
                    }
                }
            }
        }
    }
    
    // Popular cell constraints for problem type 2
    void addPopularCellConstraints() {
        for (const auto& cell : popularCells) {
            const int px = cell.first;
            const int py = cell.second;
            std::vector<int> passingVars;
            
            for (int line = 0; line < numLines; ++line) {
                for (int dir = 0; dir < 4; ++dir) {
                    for (int turn = 0; turn <= maxTurns; ++turn) {
                        passingVars.push_back(getCellVar(px, py, line, dir, turn));
                    }
                }
            }
            
            // At least one metro line must pass through this popular cell
            addAtLeastOne(passingVars);
        }
    }
};

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <input_file_prefix>" << std::endl;
        return 1;
    }
    
    std::string prefix(argv[1]);
    std::string inputFile = prefix + ".city";
    std::string outputFile = prefix + ".satinput";
    
    MetroSATEncoder encoder;
    
    if (!encoder.loadProblem(inputFile)) {
        std::cerr << "Error: Could not read input file " << inputFile << std::endl;
        return 1;
    }
    
    encoder.generateSAT();
    encoder.writeSAT(outputFile);
    
    return 0;
}