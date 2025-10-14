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
     long long gridWidth;      // N columns
     long long gridHeight;     // M rows  
     long long numLines;       // K metro lines
     long long maxTurns;       // J max turns per line
     long long problemType;    // 1 or 2 (basic or with popular cells)

    //Output file
    std::ofstream output;    
    
    // Variable counter for SAT encoding
     long long variableCounter;
     long long clauseCounter;
    
    // Grid representation: -1 = normal, 0 = start, 1 = end
    std::vector<std::vector<int>> gridMap;
    
    // Metro line data
    struct Railway {
         long long startX, startY;
         long long endX, endY;
    };
    std::vector<Railway> railways;
    
    // Popular cells for problem type 2
    std::vector<std::pair<int, int>> popularCells;
    
    
    // Direction encoding: 0=North, 1=East, 2=South, 3=West
    enum Direction { NORTH = 0, EAST = 1, SOUTH = 2, WEST = 3 };
    
public:
    MetroSATEncoder() : variableCounter(0), clauseCounter(0) {}
    
    // Read input from file
    bool loadProblem(const std::string& filename) {
        std::ifstream input(filename);
        if (!input.is_open()) return false;
        
        input >> problemType >> gridWidth >> gridHeight >> numLines >> maxTurns;
        
        // Initialize grid
        gridMap.assign(gridHeight, std::vector<int>(gridWidth, -1));
        railways.resize(numLines);
        
        if (problemType==1){
            // Read metro lines
            for ( long long i = 0; i < numLines; ++i) {
                input >> railways[i].startX >> railways[i].startY;
                input >> railways[i].endX >> railways[i].endY;
                
                gridMap[railways[i].startY][railways[i].startX] = 0;  // Mark start
                gridMap[railways[i].endY][railways[i].endX] = 1;      // Mark end
            }
        }
        // Read popular cells if problem type 2
        else if (problemType == 2) {
             long long numPopular;
            input >> numPopular;
            popularCells.resize(numPopular);

            for ( long long i = 0; i < numLines; ++i) {
                input >> railways[i].startX >> railways[i].startY;
                input >> railways[i].endX >> railways[i].endY;
                
                gridMap[railways[i].startY][railways[i].startX] = 0;  // Mark start
                gridMap[railways[i].endY][railways[i].endX] = 1;      // Mark end
            }

            for ( long long i = 0; i < numPopular; ++i) {
                input >> popularCells[i].first >> popularCells[i].second;
            }
        }else{
            std::cout<<"Error"<<std::endl;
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

        //Opening file
        output.open(outputFile);
        
        // Reserve top line
        output << std::string(60, ' ') << "\n";
        
        // Write clauses
        generateSAT();
        output.close();

        // Write top line
        std::fstream update(outputFile, std::ios::in | std::ios::out);
        update.seekp(0, std::ios::beg);
        update << "p cnf " << variableCounter << " " << clauseCounter;
        update.close();
    }
    
private:
    // Variable encoding for cell (x,y) with line k, direction d, turn t
     long long getCellVar( long long x,  long long y,  long long line,  long long dir,  long long turn) {
        return 1 + (line * gridHeight * gridWidth * 4 * (maxTurns + 2)) +
               (x * gridHeight * 4 * (maxTurns + 2)) +
               (y * 4 * (maxTurns + 2)) +
               (dir * (maxTurns + 2)) + turn;
    }
    
    // Variable for terminal state of line k at turn t
     long long getTerminalVar( long long line,  long long turn) {
         long long base = numLines * gridHeight * gridWidth * 4 * (maxTurns + 2);
        return 1 + base + (line * (maxTurns + 2)) + turn;
    }
    
    // Calculate maximum variable needed
     long long calculateMaxVariable() {
        return getTerminalVar(numLines - 1, maxTurns + 1) +100; // Extra buffer
    }
    
    // Get next available variable for auxiliary variables
     long long getNextVar() {
        return ++variableCounter;
    }
    
    // Add at-most-one constra long long using sequential counter encoding
    void addAtMostOne(const std::vector<int>& vars) {
        if (vars.size() <= 1) return;
        
        if (vars.size() == 2) {
            output << -vars[0] << " " << -vars[1] << " 0\n";
            ++clauseCounter;
            return;
        }
        
        // Sequential counter encoding for efficiency
        std::vector<int> auxVars;
        for (size_t i = 0; i < vars.size() - 1; ++i) {
            auxVars.push_back(getNextVar());
        }
        
        // First variable implies first auxiliary
        output << -vars[0] << " " << auxVars[0] << " 0\n";
        ++clauseCounter;
        
        // Middle variables
        for (size_t i = 1; i < vars.size() - 1; ++i) {
            output << -vars[i] << " " << auxVars[i] << " 0\n";
            output << -auxVars[i - 1] << " " << auxVars[i] << " 0\n";
            output << -vars[i] << " " << -auxVars[i - 1] << " 0\n";
            clauseCounter+=3;
        }
        
        // Last variable
        output << -vars.back() << " " << -auxVars.back() << " 0\n";
        ++clauseCounter;
    }
    
    // Add at-least-one constraint
    void addAtLeastOne(const std::vector<int>& vars) {

        if (vars.empty()) return;

        for ( long long lit : vars) {
            output << lit << " ";
        }
        output << "0\n";
        ++clauseCounter;
    }
    
    // Add exactly-one constraint
    void addExactlyOne(const std::vector<int>& vars) {
        addAtLeastOne(vars);
        addAtMostOne(vars);
    }
    
    // Each cell can have at most one metro line passing through
    void addCellOccupancyConstraints() {
        for ( long long x = 0; x < gridWidth; ++x) {
            for ( long long y = 0; y < gridHeight; ++y) {
                if (gridMap[y][x] == 1) continue; // Skip end cells
                
                std::vector<int> cellVars;
                for ( long long line = 0; line < numLines; ++line) {
                    for ( long long dir = 0; dir < 4; ++dir) {
                        for ( long long turn = 0; turn <= maxTurns; ++turn) {
                            cellVars.push_back(getCellVar(x, y, line, dir, turn));
                        }
                    }
                }
                addAtMostOne(cellVars);
            }
        }
    }
    
    // Start po long long must have exactly one outgoing arrow at turn 0
    void addStartPointConstraints() {
        for ( long long line = 0; line < numLines; ++line) {
             long long sx = railways[line].startX;
             long long sy = railways[line].startY;
            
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
            for ( long long turn = 1; turn <= maxTurns; ++turn) {
                for ( long long dir = 0; dir < 4; ++dir) {
                    output << -getCellVar(sx, sy, line, dir, turn) << " 0\n";
                    ++clauseCounter;
                }
            }
            
            // No other line can enter the start cell
            preventEntryToCell(sx, sy, -1);
        }
    }
    
    // End po long long must have exactly one incoming arrow
    void addEndPointConstraints() {
        for ( long long line = 0; line < numLines; ++line) {
             long long ex = railways[line].endX;
             long long ey = railways[line].endY;
            
            std::vector<int> incomingVars;
            
            for ( long long turn = 0; turn <= maxTurns; ++turn) {
                // Check all adjacent cells that can po long long to end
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
            for ( long long turn = 0; turn <= maxTurns; ++turn) {
                if (ex > 0 && gridMap[ey][ex - 1] != 1) {
                    output << -getCellVar(ex - 1, ey, line, EAST, turn) << " "<< getTerminalVar(line, turn) << " 0\n";
                    ++clauseCounter;
                }
                if (ex < gridWidth - 1 && gridMap[ey][ex + 1] != 1) {
                    output << -getCellVar(ex + 1, ey, line, WEST, turn) <<" "<< getTerminalVar(line, turn) << " 0\n";
                    ++clauseCounter;
                }
                if (ey > 0 && gridMap[ey - 1][ex] != 1) {
                    output << -getCellVar(ex, ey - 1, line, SOUTH, turn) <<" "<< getTerminalVar(line, turn) << " 0\n";
                    ++clauseCounter;
                }
                if (ey < gridHeight - 1 && gridMap[ey + 1][ex] != 1) {
                    output << -getCellVar(ex, ey + 1, line, NORTH, turn) <<" "<< getTerminalVar(line, turn) << " 0\n";
                    ++clauseCounter;
                }
            }
            
            // No other lines can enter this end cell
            preventEntryToCell(ex, ey, line);
        }
    }
    
    // Prevent entry to a specific cell (except for allowed line)
    void preventEntryToCell( long long x,  long long y,  long long allowedLine) {
        for ( long long line = 0; line < numLines; ++line) {
            if (line == allowedLine) continue;
            
            for ( long long turn = 0; turn <= maxTurns; ++turn) {
                if (x > 0 && gridMap[y][x - 1] != 1) {
                    output << -getCellVar(x - 1, y, line, EAST, turn) << " 0\n";
                    ++clauseCounter;
                }
                if (x < gridWidth - 1 && gridMap[y][x + 1] != 1) {
                    output << -getCellVar(x + 1, y, line, WEST, turn) << " 0\n";
                    ++clauseCounter;
                }
                if (y > 0 && gridMap[y - 1][x] != 1) {
                    output << -getCellVar(x, y - 1, line, SOUTH, turn) << " 0\n";
                    ++clauseCounter;
                }
                if (y < gridHeight - 1 && gridMap[y + 1][x] != 1) {
                    output << -getCellVar(x, y + 1, line, NORTH, turn) << " 0\n";
                    ++clauseCounter;
                }
            }
        }
    }
    
    // Boundary constraints - no arrows pointing outside grid
    void addBoundaryConstraints() {
        // Left boundary
        for ( long long y = 0; y < gridHeight; ++y) {
            if (gridMap[y][0] == 1) continue;
            for ( long long line = 0; line < numLines; ++line) {
                for ( long long turn = 0; turn <= maxTurns; ++turn) {
                    output << -getCellVar(0, y, line, WEST, turn) << " 0\n";
                    ++clauseCounter;
                }
            }
        }
        
        // Right boundary
        for ( long long y = 0; y < gridHeight; ++y) {
            if (gridMap[y][gridWidth - 1] == 1) continue;
            for ( long long line = 0; line < numLines; ++line) {
                for ( long long turn = 0; turn <= maxTurns; ++turn) {
                    output << -getCellVar(gridWidth - 1, y, line, EAST, turn) << " 0\n";
                    ++clauseCounter;
                }
            }
        }
        
        // Top boundary
        for ( long long x = 0; x < gridWidth; ++x) {
            if (gridMap[0][x] == 1) continue;
            for ( long long line = 0; line < numLines; ++line) {
                for ( long long turn = 0; turn <= maxTurns; ++turn) {
                    output << -getCellVar(x, 0, line, NORTH, turn) << " 0\n";
                    ++clauseCounter;
                }
            }
        }
        
        // Bottom boundary
        for ( long long x = 0; x < gridWidth; ++x) {
            if (gridMap[gridHeight - 1][x] == 1) continue;
            for ( long long line = 0; line < numLines; ++line) {
                for ( long long turn = 0; turn <= maxTurns; ++turn) {
                    output << -getCellVar(x, gridHeight - 1, line, SOUTH, turn) << " 0\n";
                    ++clauseCounter;
                }
            }
        }
    }
    
    // Path continuity constraints
    void addPathContinuityConstraints() {
        for ( long long line = 0; line < numLines; ++line) {
            for ( long long turn = 0; turn <= maxTurns; ++turn) {
                for ( long long x = 0; x < gridWidth; ++x) {
                    for ( long long y = 0; y < gridHeight; ++y) {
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
    void addForwardPropagation( long long x,  long long y,  long long line,  long long turn) {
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

                for ( long long lit : nextOptions){
                    output << lit << " ";
                }

                output << "0\n";
                ++clauseCounter;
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
                
                for ( long long lit : nextOptions){
                    output << lit << " ";
                }

                output << "0\n";
                ++clauseCounter;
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
                
                for ( long long lit : nextOptions){
                    output << lit << " ";
                }

                output << "0\n";
                ++clauseCounter;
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
             
                for ( long long lit : nextOptions){
                    output << lit << " ";
                }

                output << "0\n";
                ++clauseCounter;
            }
        }
    }
    
    // Backward requirement - arrow must come from somewhere
    void addBackwardRequirement( long long x,  long long y,  long long line,  long long turn) {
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

                for ( long long lit : sources){
                    output << lit << " ";
                }
                output << "0\n";
                ++clauseCounter;
            } else {
                output << -getCellVar(x, y, line, EAST, turn) << " 0\n";
                ++clauseCounter;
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
                for ( long long lit : sources){
                    output << lit << " ";
                }
                output << "0\n";
                ++clauseCounter;
            } else {
                output << -getCellVar(x, y, line, WEST, turn) << " 0\n";
                ++clauseCounter;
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
                for ( long long lit : sources){
                    output << lit << " ";
                }
                output << "0\n";
                ++clauseCounter;
            } else {
                output << -getCellVar(x, y, line, NORTH, turn) << " 0\n";
                ++clauseCounter;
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
                for ( long long lit : sources){
                    output << lit << " ";
                }
                output << "0\n";
                ++clauseCounter;
            } else {
                output << -getCellVar(x, y, line, SOUTH, turn) << " 0\n";
                ++clauseCounter;
            }
        }
    }
    
    // Terminal variable constraints
    void addTerminalVariableConstraints() {
        for ( long long line = 0; line < numLines; ++line) {
            std::vector<int> termVars;
            for ( long long turn = 0; turn <= maxTurns; ++turn) {
                termVars.push_back(getTerminalVar(line, turn));
            }
            addExactlyOne(termVars);
            
            // No invalid terminal state
            output << -getTerminalVar(line, maxTurns + 1) << " 0\n";
            ++clauseCounter;
        }
        
        // No arrows on normal cells at invalid turn
        for ( long long x = 0; x < gridWidth; ++x) {
            for ( long long y = 0; y < gridHeight; ++y) {
                if (gridMap[y][x] == 1) continue;
                for ( long long line = 0; line < numLines; ++line) {
                    for ( long long dir = 0; dir < 4; ++dir) {
                        output << -getCellVar(x, y, line, dir, maxTurns + 1) << " 0\n";
                        ++clauseCounter;
                    }
                }
            }
        }
    }
    
    // Popular cell constraints for problem type 2
    void addPopularCellConstraints() {
        for (const auto& cell : popularCells) {
            const  long long px = cell.first;
            const  long long py = cell.second;
            std::vector<int> passingVars;
            
            for ( long long line = 0; line < numLines; ++line) {
                for ( long long dir = 0; dir < 4; ++dir) {
                    for ( long long turn = 0; turn <= maxTurns; ++turn) {
                        passingVars.push_back(getCellVar(px, py, line, dir, turn));
                    }
                }
            }
            
            // At least one metro line must pass through this popular cell
            addAtLeastOne(passingVars);
        }
    }
};

int main( int argc, char* argv[]) {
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
    
    encoder.writeSAT(outputFile);
    
    return 0;
}
