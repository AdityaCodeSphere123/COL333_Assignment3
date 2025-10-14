#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <algorithm>
#include <memory>

using namespace std;

class MetroSATEncoder {
private:
    // Problem parameters
     long long gridWidth;      // N columns
     long long gridHeight;     // M rows  
     long long numLines;       // K metro lines
     long long maxTurns;       // J max turns per line
     long long problemType;    // 1 or 2 (basic or with popular cells)

    //Output file
    ofstream output;    
    
    // Variable counter for SAT encoding
    long long variableCounter;
    long long clauseCounter;
    
    // Grid representation: -1 = normal, 0 = start, 1 = end
    //vector<vector<bool>> start_cells_grid;
    vector<vector<bool>> end_cells_grid;
    
    // Metro line data
    struct Railway {
         long long startX, startY;
         long long endX, endY;
    };
    vector<Railway> railways;
    
    // Popular cells for problem type 2
    vector<pair<int, int>> popularCells;
    
    // Direction encoding: 0=North, 1=East, 2=South, 3=West
    
public:
    MetroSATEncoder() : variableCounter(0), clauseCounter(0) {}
    
    // Read input from file
    bool loadProblem(const string& filename) {
        ifstream input(filename);
        if (!input.is_open()) return false;
        
        input >> problemType >> gridWidth >> gridHeight >> numLines >> maxTurns;
        
        // Initialize grid
        //start_cells_grid.assign(gridHeight, vector<bool>(gridWidth, false));
        end_cells_grid.assign(gridHeight, vector<bool>(gridWidth, false));
        railways.resize(numLines);
        
        if (problemType==1){
            // Read metro lines
            for ( long long i = 0; i < numLines; ++i) {
                input >> railways[i].startX >> railways[i].startY;
                input >> railways[i].endX >> railways[i].endY;
                
                //start_cells_grid[railways[i].startY][railways[i].startX] = true;  // Mark start
                end_cells_grid[railways[i].endY][railways[i].endX] = true;      // Mark end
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
                
                //start_cells_grid[railways[i].startY][railways[i].startX] = true;  // Mark start
                end_cells_grid[railways[i].endY][railways[i].endX] = true;      // Mark end
            }

            for ( long long i = 0; i < numPopular; ++i) {
                input >> popularCells[i].first >> popularCells[i].second;
            }
        }else{
            cout<<"Error"<<endl;
        }
        
        input.close();
        return true;
    }
    
    // Generate SAT encoding
    void generateSAT() {
        // Reserve initial variable space
        variableCounter = getTerminalVar(numLines - 1, maxTurns + 1) +100;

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
    void writeSAT(const string& outputFile) {

        //Opening file
        output.open(outputFile);
        
        // Reserve top line
        output << string(60, ' ') << "\n";
        
        // Write clauses
        generateSAT();
        output.close();

        // Write top line
        fstream update(outputFile, ios::in | ios::out);
        update.seekp(0, ios::beg);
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
    
    // Add at-most-one constra long long using sequential counter encoding
    void addAtMostOne(const vector<int>& vars) {
        if (vars.size() <= 1) return;
        
        if (vars.size() == 2) {
            output << -vars[0] << " " << -vars[1] << " 0\n";
            ++clauseCounter;
            return;
        }
        
        // Sequential counter encoding for efficiency
        vector<int> auxVars;
        for (size_t i = 0; i < vars.size() - 1; ++i) {
            ++variableCounter;
            auxVars.push_back(variableCounter);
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
    void addAtLeastOne(const vector<int>& vars) {

        if (vars.empty()) return;

        for ( long long lit : vars) {
            output << lit << " ";
        }
        output << "0\n";
        ++clauseCounter;
    }
    
    // Add exactly-one constraint
    void addExactlyOne(const vector<int>& vars) {
        addAtLeastOne(vars);
        addAtMostOne(vars);
    }
    
    // Each cell can have at most one metro line passing through
    void addCellOccupancyConstraints() {
        for ( long long x = 0; x < gridWidth; ++x) {
            for ( long long y = 0; y < gridHeight; ++y) {
                if (end_cells_grid[y][x] == true) continue; // Skip end cells
                
                vector<int> cellVars;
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
            
            vector<int> startVars;
            
            // Check all valid directions from start
            if (sx + 1 < gridWidth && end_cells_grid[sy][sx + 1] != true) {
                startVars.push_back(getCellVar(sx, sy, line, 1, 0));
            }
            if (sx - 1 >= 0 && end_cells_grid[sy][sx - 1] != true) {
                startVars.push_back(getCellVar(sx, sy, line, 3, 0));
            }
            if (sy + 1 < gridHeight && end_cells_grid[sy + 1][sx] != true) {
                startVars.push_back(getCellVar(sx, sy, line, 2, 0));
            }
            if (sy - 1 >= 0 && end_cells_grid[sy - 1][sx] != true) {
                startVars.push_back(getCellVar(sx, sy, line, 0, 0));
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
            
            vector<int> incomingVars;
            
            for ( long long turn = 0; turn <= maxTurns; ++turn) {
                // Check all adjacent cells that can po long long to end
                if (ex > 0 && end_cells_grid[ey][ex - 1] != true) {
                    incomingVars.push_back(getCellVar(ex - 1, ey, line, 1, turn));
                }
                if (ex < gridWidth - 1 && end_cells_grid[ey][ex + 1] != true) {
                    incomingVars.push_back(getCellVar(ex + 1, ey, line, 3, turn));
                }
                if (ey > 0 && end_cells_grid[ey - 1][ex] != true) {
                    incomingVars.push_back(getCellVar(ex, ey - 1, line, 2, turn));
                }
                if (ey < gridHeight - 1 && end_cells_grid[ey + 1][ex] != true) {
                    incomingVars.push_back(getCellVar(ex, ey + 1, line, 0, turn));
                }
            }
            
            addExactlyOne(incomingVars);
            
            // Link incoming arrows to terminal variables
            for ( long long turn = 0; turn <= maxTurns; ++turn) {
                if (ex > 0 && end_cells_grid[ey][ex - 1] != true) {
                    output << -getCellVar(ex - 1, ey, line, 1, turn) << " "<< getTerminalVar(line, turn) << " 0\n";
                    ++clauseCounter;
                }
                if (ex < gridWidth - 1 && end_cells_grid[ey][ex + 1] != true) {
                    output << -getCellVar(ex + 1, ey, line, 3, turn) <<" "<< getTerminalVar(line, turn) << " 0\n";
                    ++clauseCounter;
                }
                if (ey > 0 && end_cells_grid[ey - 1][ex] != true) {
                    output << -getCellVar(ex, ey - 1, line, 2, turn) <<" "<< getTerminalVar(line, turn) << " 0\n";
                    ++clauseCounter;
                }
                if (ey < gridHeight - 1 && end_cells_grid[ey + 1][ex] != true) {
                    output << -getCellVar(ex, ey + 1, line, 0, turn) <<" "<< getTerminalVar(line, turn) << " 0\n";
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
                if (x > 0 && end_cells_grid[y][x - 1] != true) {
                    output << -getCellVar(x - 1, y, line, 1, turn) << " 0\n";
                    ++clauseCounter;
                }
                if (x < gridWidth - 1 && end_cells_grid[y][x + 1] != true) {
                    output << -getCellVar(x + 1, y, line, 3, turn) << " 0\n";
                    ++clauseCounter;
                }
                if (y > 0 && end_cells_grid[y - 1][x] != true) {
                    output << -getCellVar(x, y - 1, line, 2, turn) << " 0\n";
                    ++clauseCounter;
                }
                if (y < gridHeight - 1 && end_cells_grid[y + 1][x] != true) {
                    output << -getCellVar(x, y + 1, line, 0, turn) << " 0\n";
                    ++clauseCounter;
                }
            }
        }
    }
    
    // Boundary constraints - no arrows pointing outside grid
    void addBoundaryConstraints() {
        // Left boundary
        for ( long long y = 0; y < gridHeight; ++y) {
            if (end_cells_grid[y][0] == true) continue;
            for ( long long line = 0; line < numLines; ++line) {
                for ( long long turn = 0; turn <= maxTurns; ++turn) {
                    output << -getCellVar(0, y, line, 3, turn) << " 0\n";
                    ++clauseCounter;
                }
            }
        }
        
        // Right boundary
        for ( long long y = 0; y < gridHeight; ++y) {
            if (end_cells_grid[y][gridWidth - 1] == true) continue;
            for ( long long line = 0; line < numLines; ++line) {
                for ( long long turn = 0; turn <= maxTurns; ++turn) {
                    output << -getCellVar(gridWidth - 1, y, line, 1, turn) << " 0\n";
                    ++clauseCounter;
                }
            }
        }
        
        // Top boundary
        for ( long long x = 0; x < gridWidth; ++x) {
            if (end_cells_grid[0][x] == true) continue;
            for ( long long line = 0; line < numLines; ++line) {
                for ( long long turn = 0; turn <= maxTurns; ++turn) {
                    output << -getCellVar(x, 0, line, 0, turn) << " 0\n";
                    ++clauseCounter;
                }
            }
        }
        
        // Bottom boundary
        for ( long long x = 0; x < gridWidth; ++x) {
            if (end_cells_grid[gridHeight - 1][x] == true) continue;
            for ( long long line = 0; line < numLines; ++line) {
                for ( long long turn = 0; turn <= maxTurns; ++turn) {
                    output << -getCellVar(x, gridHeight - 1, line, 2, turn) << " 0\n";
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
                        if (end_cells_grid[y][x] == true) continue;
                        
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
        // 1 arrow
        if (x < gridWidth - 1 && end_cells_grid[y][x + 1] != true) {
            vector<int> nextOptions;
            nextOptions.push_back(getCellVar(x + 1, y, line, 1, turn));
            if (turn < maxTurns) {
                nextOptions.push_back(getCellVar(x + 1, y, line, 0, turn + 1));
                nextOptions.push_back(getCellVar(x + 1, y, line, 2, turn + 1));
            }
            if (!nextOptions.empty()) {
                nextOptions.insert(nextOptions.begin(), -getCellVar(x, y, line, 1, turn));

                for ( long long lit : nextOptions){
                    output << lit << " ";
                }

                output << "0\n";
                ++clauseCounter;
            }
        }
        
        // 3 arrow
        if (x > 0 && end_cells_grid[y][x - 1] != true) {
            vector<int> nextOptions;
            nextOptions.push_back(getCellVar(x - 1, y, line, 3, turn));
            if (turn < maxTurns) {
                nextOptions.push_back(getCellVar(x - 1, y, line, 0, turn + 1));
                nextOptions.push_back(getCellVar(x - 1, y, line, 2, turn + 1));
            }
            if (!nextOptions.empty()) {
                nextOptions.insert(nextOptions.begin(), -getCellVar(x, y, line, 3, turn));
                
                for ( long long lit : nextOptions){
                    output << lit << " ";
                }

                output << "0\n";
                ++clauseCounter;
            }
        }
        
        // 0 arrow
        if (y > 0 && end_cells_grid[y - 1][x] != true) {
            vector<int> nextOptions;
            nextOptions.push_back(getCellVar(x, y - 1, line, 0, turn));
            if (turn < maxTurns) {
                nextOptions.push_back(getCellVar(x, y - 1, line, 1, turn + 1));
                nextOptions.push_back(getCellVar(x, y - 1, line, 3, turn + 1));
            }
            if (!nextOptions.empty()) {
                nextOptions.insert(nextOptions.begin(), -getCellVar(x, y, line, 0, turn));
                
                for ( long long lit : nextOptions){
                    output << lit << " ";
                }

                output << "0\n";
                ++clauseCounter;
            }
        }
        
        // 2 arrow
        if (y < gridHeight - 1 && end_cells_grid[y + 1][x] != true) {
            vector<int> nextOptions;
            nextOptions.push_back(getCellVar(x, y + 1, line, 2, turn));
            if (turn < maxTurns) {
                nextOptions.push_back(getCellVar(x, y + 1, line, 1, turn + 1));
                nextOptions.push_back(getCellVar(x, y + 1, line, 3, turn + 1));
            }
            if (!nextOptions.empty()) {
                nextOptions.insert(nextOptions.begin(), -getCellVar(x, y, line, 2, turn));
             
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
        // For 1 arrow at (x,y)
        {
            vector<int> sources;
            if (x > 0 && end_cells_grid[y][x - 1] != true) {
                sources.push_back(getCellVar(x - 1, y, line, 1, turn));
            }
            if (turn > 0) {
                if (y > 0 && end_cells_grid[y - 1][x] != true) {
                    sources.push_back(getCellVar(x, y - 1, line, 2, turn - 1));
                }
                if (y < gridHeight - 1 && end_cells_grid[y + 1][x] != true) {
                    sources.push_back(getCellVar(x, y + 1, line, 0, turn - 1));
                }
            }
            if (!sources.empty()) {
                sources.insert(sources.begin(), -getCellVar(x, y, line, 1, turn));

                for ( long long lit : sources){
                    output << lit << " ";
                }
                output << "0\n";
                ++clauseCounter;
            } else {
                output << -getCellVar(x, y, line, 1, turn) << " 0\n";
                ++clauseCounter;
            }
        }
        
        // For 3 arrow at (x,y)
        {
            vector<int> sources;
            if (x < gridWidth - 1 && end_cells_grid[y][x + 1] != true) {
                sources.push_back(getCellVar(x + 1, y, line, 3, turn));
            }
            if (turn > 0) {
                if (y > 0 && end_cells_grid[y - 1][x] != true) {
                    sources.push_back(getCellVar(x, y - 1, line, 2, turn - 1));
                }
                if (y < gridHeight - 1 && end_cells_grid[y + 1][x] != true) {
                    sources.push_back(getCellVar(x, y + 1, line, 0, turn - 1));
                }
            }
            if (!sources.empty()) {
                sources.insert(sources.begin(), -getCellVar(x, y, line, 3, turn));
                for ( long long lit : sources){
                    output << lit << " ";
                }
                output << "0\n";
                ++clauseCounter;
            } else {
                output << -getCellVar(x, y, line, 3, turn) << " 0\n";
                ++clauseCounter;
            }
        }
        
        // For 0 arrow at (x,y)
        {
            vector<int> sources;
            if (y < gridHeight - 1 && end_cells_grid[y + 1][x] != true) {
                sources.push_back(getCellVar(x, y + 1, line, 0, turn));
            }
            if (turn > 0) {
                if (x > 0 && end_cells_grid[y][x - 1] != true) {
                    sources.push_back(getCellVar(x - 1, y, line, 1, turn - 1));
                }
                if (x < gridWidth - 1 && end_cells_grid[y][x + 1] != true) {
                    sources.push_back(getCellVar(x + 1, y, line, 3, turn - 1));
                }
            }
            if (!sources.empty()) {
                sources.insert(sources.begin(), -getCellVar(x, y, line, 0, turn));
                for ( long long lit : sources){
                    output << lit << " ";
                }
                output << "0\n";
                ++clauseCounter;
            } else {
                output << -getCellVar(x, y, line, 0, turn) << " 0\n";
                ++clauseCounter;
            }
        }
        
        // For 2 arrow at (x,y)
        {
            vector<int> sources;
            if (y > 0 && end_cells_grid[y - 1][x] != true) {
                sources.push_back(getCellVar(x, y - 1, line, 2, turn));
            }
            if (turn > 0) {
                if (x > 0 && end_cells_grid[y][x - 1] != true) {
                    sources.push_back(getCellVar(x - 1, y, line, 1, turn - 1));
                }
                if (x < gridWidth - 1 && end_cells_grid[y][x + 1] != true) {
                    sources.push_back(getCellVar(x + 1, y, line, 3, turn - 1));
                }
            }
            if (!sources.empty()) {
                sources.insert(sources.begin(), -getCellVar(x, y, line, 2, turn));
                for ( long long lit : sources){
                    output << lit << " ";
                }
                output << "0\n";
                ++clauseCounter;
            } else {
                output << -getCellVar(x, y, line, 2, turn) << " 0\n";
                ++clauseCounter;
            }
        }
    }
    
    // Terminal variable constraints
    void addTerminalVariableConstraints() {
        for ( long long line = 0; line < numLines; ++line) {
            vector<int> termVars;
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
                if (end_cells_grid[y][x] == true) continue;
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
            vector<int> passingVars;
            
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
        cerr << "Usage: " << argv[0] << " <input_file_prefix>" << endl;
        return 1;
    }
    
    string prefix(argv[1]);
    string inputFile = prefix + ".city";
    string outputFile = prefix + ".satinput";
    
    MetroSATEncoder encoder;
    
    if (!encoder.loadProblem(inputFile)) {
        cerr << "Error: Could not read input file " << inputFile << endl;
        return 1;
    }
    
    encoder.writeSAT(outputFile);
    
    return 0;
}
