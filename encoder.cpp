#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <algorithm>
#include <memory>

using namespace std;

class MetroSATEncoder {
private:
    // Problem Parameters
    int gridWidth;      // N: Number of columns
    int gridHeight;     // M: Number of rows
    int numLines;       // K: Number of metro lines
    int maxTurns;       // J: Maximum allowed turns
    int problemType;    // Scenario 1 or 2

    // Grid and Metro Line Data
    vector<vector<int>> gridMap; // -1: normal, 0: start, 1: end
    struct MetroLine {
        int startX, startY, endX, endY;
    };
    vector<MetroLine> lines;
    vector<pair<int, int>> popularCells;

    // SAT Formula Storage
    vector<vector<int>> clauses;


    int variableCounter;


    int turnsRange; // Cache J+2 for efficiency

    // Direction constants
    enum Direction { NORTH = 0, EAST = 1, SOUTH = 2, WEST = 3 };

    // Cache for frequently used computations
    int cellVarBase;
    int endVarBase;

public:
    MetroSATEncoder() : variableCounter(0), problemType(0), gridWidth(0), 
                       gridHeight(0), numLines(0), maxTurns(0), turnsRange(0) {}

    bool loadProblem(const string& filename) {
        ifstream inputFile(filename);
        if (!inputFile.is_open()) {
            cerr << "Error: Could not open input file " << filename << endl;
            return false;
        }

        if (problemType == 1) {
            
            inputFile >> problemType >> gridWidth >> gridHeight >> numLines >> maxTurns;
            turnsRange = maxTurns + 2; // Update this value

            gridMap.assign(gridHeight, vector<int>(gridWidth, -1));
            lines.resize(numLines);

            for (int i = 0; i < numLines; ++i) {
                inputFile >> lines[i].startX >> lines[i].startY >> lines[i].endX >> lines[i].endY;
                gridMap[lines[i].startY][lines[i].startX] = 0;  // Mark start
                gridMap[lines[i].endY][lines[i].endX] = 1;      // Mark end
            }
        }
        else if (problemType == 2) {
            int numPopular;
            inputFile >> problemType >> gridWidth >> gridHeight >> numLines >> maxTurns >> numPopular;;
            turnsRange = maxTurns + 2; // Update this value

            gridMap.assign(gridHeight, vector<int>(gridWidth, -1));
            lines.resize(numLines);

            for (int i = 0; i < numLines; ++i) {
                inputFile >> lines[i].startX >> lines[i].startY >> lines[i].endX >> lines[i].endY;
                gridMap[lines[i].startY][lines[i].startX] = 0;  // Mark start
                gridMap[lines[i].endY][lines[i].endX] = 1;      // Mark end
            }

            popularCells.resize(numPopular);
            for (int i = 0; i < numPopular; ++i) {
                inputFile >> popularCells[i].first >> popularCells[i].second;
            }
        }

        inputFile.close();
        
        // Pre-calculate base offsets for efficiency
        cellVarBase = 1;
        endVarBase = 1 + (long long)numLines * gridHeight * gridWidth * turnsRange * 4;
        
        return true;
    }

    void writeSAT(const string& outputFile) {
        // Reserve space for better performance
        clauses.reserve(100000);
        
        generateClauses();

        ofstream out(outputFile);
        if (!out.is_open()) {
            cerr << "Error: Cannot open output file " << outputFile << endl;
            return;
        }

        out << "p cnf " << variableCounter << " " << clauses.size() << "\n";

        for (const auto& clause : clauses) {
            for (int literal : clause) {
                out << literal << " ";
            }
            out << "0\n";
        }
        out.close();
    }

private:
    // Optimized variable encoding with caching
    inline int getCellVar(int x, int y, int line, int turn, int dir) {
        return cellVarBase + 
               (line * gridHeight * gridWidth * turnsRange * 4) +
               (x * gridHeight * turnsRange * 4) +
               (y * turnsRange * 4) +
               (turn * 4) +
               dir;
    }

    inline int getEndVar(int line, int turn) {
        return endVarBase + (line * turnsRange * 4) + (turn * 4);
    }

    inline int nextAuxVar() {
        return ++variableCounter;
    }

    void generateClauses() {
        // Initialize variable counter properly
        variableCounter = getEndVar(numLines - 1, maxTurns + 1) + 1;

        addCellUniquenessConstraints();
        addEndVariableUniquenessConstraints();
        addStartCellConstraints();
        addEndCellConstraints();
        addBoundaryConstraints();
        addFlowConstraints();

        if (problemType == 2) {
            addPopularCellConstraints();
        }
    }

    // C1: Cell uniqueness with optimized checks
    void addCellUniquenessConstraints() {
        for (int x = 0; x < gridWidth; ++x) {
            for (int y = 0; y < gridHeight; ++y) {
                if (gridMap[y][x] == 1) continue; // Skip end cells

                vector<int> occupierVars;
                occupierVars.reserve(numLines * (maxTurns + 1) * 4);
                
                for (int line = 0; line < numLines; ++line) {
                    // Skip if this is the start cell of line k
                    if (gridMap[y][x] == 0 && lines[line].startX == x && lines[line].startY == y) {
                        continue; // Start cells have special handling
                    }
                    
                    for (int turn = 0; turn <= maxTurns; ++turn) {
                        for (int dir = 0; dir < 4; ++dir) {
                            occupierVars.push_back(getCellVar(x, y, line, turn, dir));
                        }
                    }
                    // Invalid turn state must be false
                    for (int dir = 0; dir < 4; ++dir) {
                        clauses.push_back({-getCellVar(x, y, line, maxTurns + 1, dir)});
                    }
                }
                
                if (!occupierVars.empty()) {
                    addAtMostOne(occupierVars);
                }
            }
        }
    }

    // C2: End variable uniqueness
    void addEndVariableUniquenessConstraints() {
        for (int line = 0; line < numLines; ++line) {
            vector<int> endVars;
            endVars.reserve(maxTurns + 1);
            
            for (int turn = 0; turn <= maxTurns; ++turn) {
                endVars.push_back(getEndVar(line, turn));
            }
            addExactlyOne(endVars);
            
            // Invalid turn state
            clauses.push_back({-getEndVar(line, maxTurns + 1)});
        }
    }
    
    // C3: Start cell constraints (corrected)
    void addStartCellConstraints() {
        for (int line = 0; line < numLines; ++line) {
            int sx = lines[line].startX;
            int sy = lines[line].startY;

            // Exactly one outgoing direction at turn 0
            vector<int> startVars;
            if (sx + 1 < gridWidth && gridMap[sy][sx + 1] != 1) 
                startVars.push_back(getCellVar(sx, sy, line, 0, EAST));
            if (sx > 0 && gridMap[sy][sx - 1] != 1) 
                startVars.push_back(getCellVar(sx, sy, line, 0, WEST));
            if (sy + 1 < gridHeight && gridMap[sy + 1][sx] != 1) 
                startVars.push_back(getCellVar(sx, sy, line, 0, SOUTH));
            if (sy > 0 && gridMap[sy - 1][sx] != 1) 
                startVars.push_back(getCellVar(sx, sy, line, 0, NORTH));
            
            if (!startVars.empty()) {
                addExactlyOne(startVars);
            }

            // No segments at turns > 0 for the SAME line
            for (int turn = 1; turn <= maxTurns; ++turn) {
                for (int dir = 0; dir < 4; ++dir) {
                    clauses.push_back({-getCellVar(sx, sy, line, turn, dir)});
                }
            }
            
            // No entry from any line
            preventEntryToCell(sx, sy, -1);
        }
    }

    // C4: End cell constraints
    void addEndCellConstraints() {
        for (int line = 0; line < numLines; ++line) {
            int ex = lines[line].endX;
            int ey = lines[line].endY;

            // Collect all incoming segments
            vector<int> incomingVars;
            for (int turn = 0; turn <= maxTurns; ++turn) {
                if (ex > 0 && gridMap[ey][ex - 1] != 1) 
                    incomingVars.push_back(getCellVar(ex - 1, ey, line, turn, EAST));
                if (ex < gridWidth - 1 && gridMap[ey][ex + 1] != 1) 
                    incomingVars.push_back(getCellVar(ex + 1, ey, line, turn, WEST));
                if (ey > 0 && gridMap[ey - 1][ex] != 1) 
                    incomingVars.push_back(getCellVar(ex, ey - 1, line, turn, SOUTH));
                if (ey < gridHeight - 1 && gridMap[ey + 1][ex] != 1) 
                    incomingVars.push_back(getCellVar(ex, ey + 1, line, turn, NORTH));
            }
            
            if (!incomingVars.empty()) {
                addExactlyOne(incomingVars);
            }

            // Link incoming segments to termination variables
            for (int turn = 0; turn <= maxTurns; ++turn) {
                if (ex > 0 && gridMap[ey][ex - 1] != 1) 
                    clauses.push_back({-getCellVar(ex - 1, ey, line, turn, EAST), getEndVar(line, turn)});
                if (ex < gridWidth - 1 && gridMap[ey][ex + 1] != 1) 
                    clauses.push_back({-getCellVar(ex + 1, ey, line, turn, WEST), getEndVar(line, turn)});
                if (ey > 0 && gridMap[ey - 1][ex] != 1) 
                    clauses.push_back({-getCellVar(ex, ey - 1, line, turn, SOUTH), getEndVar(line, turn)});
                if (ey < gridHeight - 1 && gridMap[ey + 1][ex] != 1) 
                    clauses.push_back({-getCellVar(ex, ey + 1, line, turn, NORTH), getEndVar(line, turn)});
            }
            
            // Prevent other lines from entering
            preventEntryToCell(ex, ey, line);
        }
    }
    
    // C5: Boundary constraints
    void addBoundaryConstraints() {
        // Left and right boundaries
        for (int y = 0; y < gridHeight; ++y) {
            if (gridMap[y][0] != 1) {
                for (int line = 0; line < numLines; ++line) {
                    for (int turn = 0; turn <= maxTurns; ++turn) {
                        clauses.push_back({-getCellVar(0, y, line, turn, WEST)});
                    }
                }
            }
            if (gridMap[y][gridWidth-1] != 1) {
                for (int line = 0; line < numLines; ++line) {
                    for (int turn = 0; turn <= maxTurns; ++turn) {
                        clauses.push_back({-getCellVar(gridWidth - 1, y, line, turn, EAST)});
                    }
                }
            }
        }
        
        // Top and bottom boundaries
        for (int x = 0; x < gridWidth; ++x) {
            if (gridMap[0][x] != 1) {
                for (int line = 0; line < numLines; ++line) {
                    for (int turn = 0; turn <= maxTurns; ++turn) {
                        clauses.push_back({-getCellVar(x, 0, line, turn, NORTH)});
                    }
                }
            }
            if (gridMap[gridHeight-1][x] != 1) {
                for (int line = 0; line < numLines; ++line) {
                    for (int turn = 0; turn <= maxTurns; ++turn) {
                        clauses.push_back({-getCellVar(x, gridHeight - 1, line, turn, SOUTH)});
                    }
                }
            }
        }
    }

    // C6: Flow constraints
    void addFlowConstraints() {
        for (int line = 0; line < numLines; ++line) {
            for (int turn = 0; turn <= maxTurns; ++turn) {
                for (int x = 0; x < gridWidth; ++x) {
                    for (int y = 0; y < gridHeight; ++y) {
                        if (gridMap[y][x] != -1) continue; // Skip start/end cells

                        addBackwardRequirement(line, x, y, turn);
                        addForwardPropagation(line, x, y, turn);
                    }
                }
            }
        }
    }

    // C7: Popular cell constraints (Scenario 2)
    void addPopularCellConstraints() {
        for (const auto& cell : popularCells) {
            vector<int> passingVars;
            passingVars.reserve(numLines * (maxTurns + 1) * 4);
            
            for (int line = 0; line < numLines; ++line) {
                for (int turn = 0; turn <= maxTurns; ++turn) {
                    for (int dir = 0; dir < 4; ++dir) {
                        passingVars.push_back(getCellVar(cell.first, cell.second, line, turn, dir));
                    }
                }
            }
            
            if (!passingVars.empty()) {
                addAtLeastOne(passingVars);
            }
        }
    }
    
    // Backward requirement helper
    void addBackwardRequirement(int line, int x, int y, int turn) {
        // EAST direction
        vector<int> sources_E = {-getCellVar(x, y, line, turn, EAST)};
        if (x > 0 && gridMap[y][x - 1] != 1) 
            sources_E.push_back(getCellVar(x - 1, y, line, turn, EAST));
        if (turn > 0) {
            if (y > 0 && gridMap[y - 1][x] != 1) 
                sources_E.push_back(getCellVar(x, y - 1, line, turn - 1, SOUTH));
            if (y < gridHeight - 1 && gridMap[y + 1][x] != 1) 
                sources_E.push_back(getCellVar(x, y + 1, line, turn - 1, NORTH));
        }
        if (sources_E.size() > 1) clauses.push_back(sources_E);

        // WEST direction
        vector<int> sources_W = {-getCellVar(x, y, line, turn, WEST)};
        if (x < gridWidth - 1 && gridMap[y][x + 1] != 1) 
            sources_W.push_back(getCellVar(x + 1, y, line, turn, WEST));
        if (turn > 0) {
            if (y > 0 && gridMap[y - 1][x] != 1) 
                sources_W.push_back(getCellVar(x, y - 1, line, turn - 1, SOUTH));
            if (y < gridHeight - 1 && gridMap[y + 1][x] != 1) 
                sources_W.push_back(getCellVar(x, y + 1, line, turn - 1, NORTH));
        }
        if (sources_W.size() > 1) clauses.push_back(sources_W);
        
        // NORTH direction
        vector<int> sources_N = {-getCellVar(x, y, line, turn, NORTH)};
        if (y < gridHeight - 1 && gridMap[y + 1][x] != 1) 
            sources_N.push_back(getCellVar(x, y + 1, line, turn, NORTH));
        if (turn > 0) {
            if (x > 0 && gridMap[y][x-1] != 1) 
                sources_N.push_back(getCellVar(x - 1, y, line, turn - 1, EAST));
            if (x < gridWidth - 1 && gridMap[y][x+1] != 1) 
                sources_N.push_back(getCellVar(x + 1, y, line, turn - 1, WEST));
        }
        if (sources_N.size() > 1) clauses.push_back(sources_N);

        // SOUTH direction
        vector<int> sources_S = {-getCellVar(x, y, line, turn, SOUTH)};
        if (y > 0 && gridMap[y - 1][x] != 1) 
            sources_S.push_back(getCellVar(x, y - 1, line, turn, SOUTH));
        if (turn > 0) {
            if (x > 0 && gridMap[y][x-1] != 1) 
                sources_S.push_back(getCellVar(x - 1, y, line, turn - 1, EAST));
            if (x < gridWidth - 1 && gridMap[y][x+1] != 1) 
                sources_S.push_back(getCellVar(x + 1, y, line, turn - 1, WEST));
        }
        if (sources_S.size() > 1) clauses.push_back(sources_S);
    }

    // Forward propagation helper
    void addForwardPropagation(int line, int x, int y, int turn) {
        // EAST direction
        if (x < gridWidth - 1 && gridMap[y][x + 1] != 1) {
            vector<int> dests = {-getCellVar(x, y, line, turn, EAST), 
                                getCellVar(x + 1, y, line, turn, EAST)};
            if (turn < maxTurns) {
                dests.push_back(getCellVar(x + 1, y, line, turn + 1, NORTH));
                dests.push_back(getCellVar(x + 1, y, line, turn + 1, SOUTH));
            }
            clauses.push_back(dests);
        } else if (x < gridWidth - 1 && gridMap[y][x + 1] == 1) {
            // Can't go through end cells (unless it's our destination)
            bool isOurEnd = false;
            for (int k = 0; k < numLines; ++k) {
                if (lines[k].endX == x + 1 && lines[k].endY == y && k == line) {
                    isOurEnd = true;
                    break;
                }
            }
            if (!isOurEnd) {
                clauses.push_back({-getCellVar(x, y, line, turn, EAST)});
            }
        }
        
        // WEST direction
        if (x > 0 && gridMap[y][x - 1] != 1) {
            vector<int> dests = {-getCellVar(x, y, line, turn, WEST), 
                                getCellVar(x - 1, y, line, turn, WEST)};
            if (turn < maxTurns) {
                dests.push_back(getCellVar(x - 1, y, line, turn + 1, NORTH));
                dests.push_back(getCellVar(x - 1, y, line, turn + 1, SOUTH));
            }
            clauses.push_back(dests);
        } else if (x > 0 && gridMap[y][x - 1] == 1) {
            bool isOurEnd = false;
            for (int k = 0; k < numLines; ++k) {
                if (lines[k].endX == x - 1 && lines[k].endY == y && k == line) {
                    isOurEnd = true;
                    break;
                }
            }
            if (!isOurEnd) {
                clauses.push_back({-getCellVar(x, y, line, turn, WEST)});
            }
        }
        
        // NORTH direction
        if (y > 0 && gridMap[y - 1][x] != 1) {
            vector<int> dests = {-getCellVar(x, y, line, turn, NORTH), 
                                getCellVar(x, y - 1, line, turn, NORTH)};
            if (turn < maxTurns) {
                dests.push_back(getCellVar(x, y - 1, line, turn + 1, EAST));
                dests.push_back(getCellVar(x, y - 1, line, turn + 1, WEST));
            }
            clauses.push_back(dests);
        } else if (y > 0 && gridMap[y - 1][x] == 1) {
            bool isOurEnd = false;
            for (int k = 0; k < numLines; ++k) {
                if (lines[k].endX == x && lines[k].endY == y - 1 && k == line) {
                    isOurEnd = true;
                    break;
                }
            }
            if (!isOurEnd) {
                clauses.push_back({-getCellVar(x, y, line, turn, NORTH)});
            }
        }
        
        // SOUTH direction
        if (y < gridHeight - 1 && gridMap[y + 1][x] != 1) {
            vector<int> dests = {-getCellVar(x, y, line, turn, SOUTH), 
                                getCellVar(x, y + 1, line, turn, SOUTH)};
            if (turn < maxTurns) {
                dests.push_back(getCellVar(x, y + 1, line, turn + 1, EAST));
                dests.push_back(getCellVar(x, y + 1, line, turn + 1, WEST));
            }
            clauses.push_back(dests);
        } else if (y < gridHeight - 1 && gridMap[y + 1][x] == 1) {
            bool isOurEnd = false;
            for (int k = 0; k < numLines; ++k) {
                if (lines[k].endX == x && lines[k].endY == y + 1 && k == line) {
                    isOurEnd = true;
                    break;
                }
            }
            if (!isOurEnd) {
                clauses.push_back({-getCellVar(x, y, line, turn, SOUTH)});
            }
        }
    }

    // Prevent entry to cell helper
    void preventEntryToCell(int x, int y, int allowedLine) {
        for (int line = 0; line < numLines; ++line) {
            if (line == allowedLine) continue;
            
            for (int turn = 0; turn <= maxTurns; ++turn) {
                if (x > 0 && gridMap[y][x - 1] != 0) 
                    clauses.push_back({-getCellVar(x - 1, y, line, turn, EAST)});
                if (x < gridWidth - 1 && gridMap[y][x + 1] != 0) 
                    clauses.push_back({-getCellVar(x + 1, y, line, turn, WEST)});
                if (y > 0 && gridMap[y - 1][x] != 0) 
                    clauses.push_back({-getCellVar(x, y - 1, line, turn, SOUTH)});
                if (y < gridHeight - 1 && gridMap[y + 1][x] != 0) 
                    clauses.push_back({-getCellVar(x, y + 1, line, turn, NORTH)});
            }
        }
    }

    // Efficient Sequential Counter encoding for at-most-one
    void addAtMostOne(const vector<int>& vars) {
        if (vars.size() <= 1) return;
        
        if (vars.size() == 2) {
            // For 2 variables, direct encoding is more efficient
            clauses.push_back({-vars[0], -vars[1]});
            return;
        }

        // Sequential counter for larger sets
        vector<int> s;
        s.reserve(vars.size() - 1);
        for (size_t i = 0; i < vars.size() - 1; ++i) {
            s.push_back(nextAuxVar());
        }

        clauses.push_back({-vars[0], s[0]});

        for (size_t i = 1; i < vars.size() - 1; ++i) {
            clauses.push_back({-vars[i], s[i]});
            clauses.push_back({-s[i - 1], s[i]});
            clauses.push_back({-vars[i], -s[i - 1]});
        }
        
        clauses.push_back({-vars.back(), -s.back()});
    }

    void addAtLeastOne(const vector<int>& vars) {
        if (!vars.empty()) {
            clauses.push_back(vars);
        }
    }

    void addExactlyOne(const vector<int>& vars) {
        addAtLeastOne(vars);
        addAtMostOne(vars);
    }
};

int main(int argc, char* argv[]) {
    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " <input_file_prefix>" << endl;
        return 1;
    }

    string prefix(argv[1]);
    string inputFile = prefix + ".city";
    string outputFile = prefix + ".satinput";

    MetroSATEncoder encoder;
    if (!encoder.loadProblem(inputFile)) {
        return 1;
    }

    encoder.writeSAT(outputFile);
    cout << "Successfully generated SAT input file: " << outputFile << endl;

    return 0;
}
