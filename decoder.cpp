// decoder.cpp
// Usage: ./decoder <input_prefix>
// Reads <prefix>.city and <prefix>.satoutput
// Writes <prefix>.metromap

#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <unordered_set>
#include <unordered_map>
#include <iomanip>
#include <algorithm>
#include <cstdlib>
#include <cctype>
#include <utility>
#include <cmath>


using namespace std;

struct Railway { int sx, sy, ex, ey; };

int main(int argc, char** argv) {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " <input_prefix>\n";
        return 1;
    }
    string prefix = argv[1];
    string cityFile = prefix + ".city";
    string satOutFile = prefix + ".satoutput";
    string metroMapFile = prefix + ".metromap";
    
    // --- Read .city ---
    ifstream fin(cityFile);
    if (!fin) {
        cerr << "Cannot open " << cityFile << "\n";
        return 1;
    }

    int problemType;
    int N, M, K, J; // N columns (width), M rows (height), K lines, J max turns
    fin >> problemType;
    if (!fin) { cerr << "Invalid .city format\n"; return 1; }

    if (problemType == 1) {
        fin >> N >> M >> K >> J;
    } else {
        // type 2 has an extra P on second line, but we only need N M K J and will read rest later
        int P;
        fin >> N >> M >> K >> J >> P;
    }

    vector<Railway> rails(K);
    for (int i = 0; i < K; ++i) {
        fin >> rails[i].sx >> rails[i].sy >> rails[i].ex >> rails[i].ey;
    }

    vector<pair<int,int>> popularCells;
    if (problemType == 2) {
        int P;
        // After reading the first line we already consumed P above, but to be robust:
        // Try to read remaining tokens until EOF for popular cells.
        // It's simpler to attempt to read until EOF.
        while (fin) {
            int a,b;
            if (!(fin >> a >> b)) break;
            popularCells.emplace_back(a,b);
        }
    }
    fin.close();

    // --- Read minisat .satoutput ---
    ifstream fsat(satOutFile);
    if (!fsat) {
        cerr << "Cannot open " << satOutFile << "\n";
        return 1;
    }

    // read entire file tokens
    vector<string> tokens;
    string tok;
    while (fsat >> tok) tokens.push_back(tok);
    fsat.close();

    // minisat typically prints "SAT" then a bunch of integers (positive/negative) ending with 0.
    // Or prints "UNSAT".
    bool isSAT = false;
    bool isUNSAT = false;
    for (auto &t : tokens) {
        if (t == "SAT") isSAT = true;
        if (t == "UNSAT") isUNSAT = true;
    }

    if (isUNSAT && !isSAT) {
        // write single "0" to metromap as required
        ofstream mout(metroMapFile);
        mout << "0\n";
        mout.close();
        cout << "UNSAT -> wrote " << metroMapFile << " with single 0.\n";
        return 0;
    }

    // find the sequence of ints after "SAT"
    vector<int> assignments;
    bool afterSAT = false;
    for (auto &t : tokens) {
        if (t == "SAT") { afterSAT = true; continue; }
        if (!afterSAT) continue;
        // parse integers, stop at first non-integer? we parse ints and ignore zeros separators
        try {
            long long v = stoll(t);
            assignments.push_back((int)v);
        } catch (...) {
            // ignore
        }
    }
    if (!afterSAT) {
        // some minisat prints just a single line of assignments without "SAT" token,
        // so try to parse all tokens as ints
        assignments.clear();
        for (auto &t2 : tokens) {
            try {
                long long v = stoll(t2);
                assignments.push_back((int)v);
            } catch (...) {
            }
        }
    }

    // flatten assignments into a set of true variables (positive integers)
    unordered_set<int> trueVars;
    trueVars.reserve(assignments.size()*2);
    for (int v : assignments) {
        if (v > 0) trueVars.insert(v);
    }

    // --- Helper functions (must match encoder.cpp encoding) ---
    // Direction encoding: 0=NORTH,1=EAST,2=SOUTH,3=WEST
    auto getCellVar = [&](int x, int y, int line, int dir, int turn)->int {
        // encoder used: 1 + (line * gridHeight * gridWidth * 4 * (maxTurns + 2)) +
        //               (x * gridHeight * 4 * (maxTurns + 2)) +
        //               (y * 4 * (maxTurns + 2)) +
        //               (dir * (maxTurns + 2)) + turn;
        int gridWidth = N;
        int gridHeight = M;
        int maxTurns = J;
        int Tdim = (maxTurns + 2);
        int perLine = gridHeight * gridWidth * 4 * Tdim;
        int val = 1
            + (line * perLine)
            + (x * gridHeight * 4 * Tdim)
            + (y * 4 * Tdim)
            + (dir * Tdim)
            + turn;
        return val;
    };

    auto getTerminalVar = [&](int line, int turn)->int {
        int gridWidth = N;
        int gridHeight = M;
        int maxTurns = J;
        int Tdim = (maxTurns + 2);
        int base = K * gridHeight * gridWidth * 4 * Tdim;
        int val = 1 + base + (line * Tdim) + turn;
        return val;
    };

    // Precompute range boundaries for "main" variables (cell + terminal)
    int Tdim = (J + 2);
    long long totalCellVars = 1LL * K * M * N * 4 * Tdim; // might fit in 32-bit but use 64
    long long totalTerminalVars = 1LL * K * Tdim;
    long long maxMainVar = 1 + totalCellVars + totalTerminalVars - 1; // last main var id

    struct OutInfo { bool present=false; int dir=-1; int turn=-1; };
    // map: for each line, for each cell (x,y), store OutInfo
    vector<vector<vector<OutInfo>>> outInfo(K, vector<vector<OutInfo>>(M, vector<OutInfo>(N)));

    // Iterate only variables in trueVars that are <= maxMainVar
    for (int v : trueVars) {
        if (v <= 0) continue;
        if (v > maxMainVar) continue; // aux vars or beyond main region
        // determine whether v is cell var or terminal var
        long long v0 = v - 1;
        long long perLine = 1LL * M * N * 4 * Tdim;
        if (v0 < perLine * K) {
            // it's a cell variable
            // invert mapping:
            long long line = v0 / perLine;
            long long rem = v0 % perLine;
            long long blockX = 1LL * M * 4 * Tdim; 
            long long x = rem / blockX;
            long long rem2 = rem % blockX;
            long long blockY = 1LL * 4 * Tdim;
            long long y = rem2 / blockY;
            long long rem3 = rem2 % blockY;
            long long dir = rem3 / Tdim;
            long long turn = rem3 % Tdim;
            if (x < 0 || x >= N || y < 0 || y >= M) continue; // safety
            int ix = (int)x, iy = (int)y, il = (int)line;
            outInfo[il][iy][ix].present = true;
            outInfo[il][iy][ix].dir = (int)dir;
            outInfo[il][iy][ix].turn = (int)turn;
        } else {
            // terminal var: we'll ignore for reconstruction (not needed)
        }
    }

    // --- Build per-line paths by walking from start to end using outgoing directions ---
    vector<string> metroLines(K); // strings of R L U D ... 0
    
    for (int line = 0; line < K; ++line) {
        int cx = rails[line].sx;
        int cy = rails[line].sy;
        int tx = rails[line].ex;
        int ty = rails[line].ey;

        string path;
        int stepLimit = N * M + 10;
        int steps = 0;
        int curx = cx, cury = cy;
        
        if (cx == tx && cy == ty) {
            metroLines[line] = string("0");
            continue;
        }

        bool failed = false;
        
        bool foundStartOut = false;
        int startDir = -1;
        if (outInfo[line][cy][cx].present) {
            startDir = outInfo[line][cy][cx].dir;
            foundStartOut = true;
        }

        if (!foundStartOut) {
            metroLines[line] = string("0");
            continue;
        }

        int dir = startDir;
        while (!(curx == tx && cury == ty) && steps < stepLimit) {
            ++steps;
            // move by dir
            int nx = curx, ny = cury;
            if (dir == 0) ny = cury - 1;       // NORTH -> up (U)
            else if (dir == 1) nx = curx + 1;  // EAST -> right (R)
            else if (dir == 2) ny = cury + 1;  // SOUTH -> down (D)
            else if (dir == 3) nx = curx - 1;  // WEST -> left (L)

            // bounds check
            if (nx < 0 || nx >= N || ny < 0 || ny >= M) {
                failed = true;
                break;
            }

            // append direction letter
            char ch = '?';
            if (dir == 0) ch = 'U';
            if (dir == 1) ch = 'R';
            if (dir == 2) ch = 'D';
            if (dir == 3) ch = 'L';
            path.push_back(ch);
            
            // if we've arrived at target, stop
            if (nx == tx && ny == ty) {
                curx = nx; cury = ny;
                break;
            }

            // determine next outgoing direction at (nx,ny)
            bool foundNext = false;
            if (outInfo[line][ny][nx].present) {
                dir = outInfo[line][ny][nx].dir;
                foundNext = true;
            }

            if (!foundNext) {
                // No outgoing arrow found at this cell for this line -> cannot continue
                failed = true;
                break;
            }

            // advance
            curx = nx; cury = ny;
        } // end walk

        if (failed || !(curx == tx && cury == ty)) {
            metroLines[line] = "0";
        } else {
            metroLines[line] = path + " 0";
        }
    } // end per-line loop

    // --- Write .metromap ---
    ofstream mout(metroMapFile);
    if (!mout) {
        cerr << "Cannot open " << metroMapFile << " for writing\n";
        return 1;
    }
    for (int i = 0; i < K; ++i) {
        mout << metroLines[i] << '\n';
    }
    mout.close();
    
    // --- GRID FILE AND TERMINAL PRINTING HAS BEEN REMOVED AS REQUESTED ---

    cout << "Wrote solution to: " << metroMapFile << "\n";
    return 0;
}
