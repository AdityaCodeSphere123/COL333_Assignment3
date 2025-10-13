// decoder.cpp
// Usage: ./decoder <input_prefix>
// Reads <prefix>.city and <prefix>.satoutput
// Writes <prefix>.metromap and <prefix>.grid
// Prints grid to stdout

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
    string gridFile = prefix + ".grid";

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
        // write empty grid
        ofstream gout(gridFile);
        for (int y = 0; y < M; ++y) {
            for (int x = 0; x < N; ++x) {
                if (x) gout << ' ';
                gout << '.';
            }
            gout << '\n';
        }
        gout.close();
        cout << "UNSAT -> wrote " << metroMapFile << " with single 0 and empty " << gridFile << "\n";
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

    // Prepare a quick lookup structure: for each (x,y,line) find if any cell variable true
    // We'll map cell occupancy to line id (single int per cell). We'll also keep direction for walking.
    vector<vector<int>> gridOccupant(M, vector<int>(N, -1)); // -1 empty, else line index
    // store outgoing direction at a cell for a given line (dir value), prefer any true var
    // because encoder ensures at most one arrow per cell across lines and turns, we can pick any
    // true var found for that (x,y,line).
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
            // line = v0 / perLine
            long long line = v0 / perLine;
            long long rem = v0 % perLine;
            // rem = (x * gridHeight * 4 * Tdim) + (y * 4 * Tdim) + (dir * Tdim) + turn
            long long blockX = 1LL * M * 4 * Tdim; // multiplier for x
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
            // mark occupancy if not already
            if (gridOccupant[iy][ix] == -1) gridOccupant[iy][ix] = il;
            else {
                // Shouldn't happen in a valid solution; prefer lower-numbered line
            }
        } else {
            // terminal var: we'll ignore for reconstruction (not needed)
        }
    }

    // --- Build per-line paths by walking from start to end using outgoing directions ---
    vector<string> metroLines(K); // strings of R L U D ... 0
    // Also build final occupancy grid (as numbers or '.'), override to ensure consistency
    vector<vector<int>> finalOccupant(M, vector<int>(N, -1));

    for (int line = 0; line < K; ++line) {
        int cx = rails[line].sx;
        int cy = rails[line].sy;
        int tx = rails[line].ex;
        int ty = rails[line].ey;

        // Start cell might not be in outInfo if something odd; but encoder ensures start has outgoing with turn=0.
        string path;
        // guard against infinite loops: limit steps
        int stepLimit = N * M * 10 + 1000;
        int steps = 0;
        int curx = cx, cury = cy;
        // mark start cell occupant
        finalOccupant[cury][curx] = line;
        // If start==end, then no steps required. Still we need to output "0" line only? But encoder had start != end
        if (cx == tx && cy == ty) {
            metroLines[line] = string("0");
            continue;
        }

        bool failed = false;
        // Find the first outgoing arrow at start: encoder constrained turn=0 at start
        bool foundStartOut = false;
        int startDir = -1;
        for (int turn = 0; turn <= J + 1; ++turn) {
            for (int dir = 0; dir < 4; ++dir) {
                // Only consider valid turn indices (encoder set start only turn=0, but check all)
                if (outInfo[line][cy][cx].present) {
                    // the entry at start will have some dir/turn
                    startDir = outInfo[line][cy][cx].dir;
                    foundStartOut = true;
                    break;
                }
            }
            if (foundStartOut) break;
        }
        if (!foundStartOut) {
            // No outgoing var at start found; fallback: scan neighbors to see which neighbor has incoming for this line
            bool found = false;
            const int dx[4] = {0,1,0,-1};
            const int dy[4] = {-1,0,1,0};
            for (int d=0; d<4 && !found; ++d) {
                int nx = cx + dx[d], ny = cy + dy[d];
                if (nx<0||nx>=N||ny<0||ny>=M) continue;
                if (outInfo[line][ny][nx].present) {
                    // if neighbor points back to start, that's incoming; we need outgoing from start though
                    // try to deduce: if neighbor has dir pointing toward start, then start has the opposite dir
                    int nd = outInfo[line][ny][nx].dir;
                    // dir codes: 0=N,1=E,2=S,3=W
                    // If neighbor at (nx,ny) points WEST and nx==cx+1 then it's pointing to start
                    // So map neighbor's dir to check
                    int tgtx = nx, tgty = ny;
                    int vx=0, vy=0;
                    if (nd==0) { vy=-1; } else if (nd==1) { vx=1; } else if (nd==2) { vy=1; } else if (nd==3) { vx=-1; }
                    if (tgtx+vx==cx && tgty+vy==cy) {
                        // neighbor's arrow points to start; so start's outgoing is opposite of that
                        startDir = (nd + 2) % 4;
                        found = true;
                        break;
                    }
                }
            }
            if (found) foundStartOut = true;
        }

        if (!foundStartOut) {
            // can't find a start outgoing, mark as failed and produce empty line "0"
            metroLines[line] = string("0");
            continue;
        }

        int dir = startDir;
        // walk until we reach end or exceed step limit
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

            // mark occupant
            finalOccupant[ny][nx] = line;

            // if we've arrived at target, stop
            if (nx == tx && ny == ty) {
                curx = nx; cury = ny;
                break;
            }

            // determine next outgoing direction at (nx,ny)
            bool foundNext = false;
            // There should be exactly one outgoing var at this cell for this line (some turn index).
            if (outInfo[line][ny][nx].present) {
                dir = outInfo[line][ny][nx].dir;
                foundNext = true;
            } else {
                // try to detect an incoming var (neighbor pointing into this cell) and deduce outgoing
                // but simpler fallback: check all 4 neighbors of (nx,ny) to find a cell that has an outgoing
                // that leads away from this cell (not robust). We'll try a simple approach:
                // Look for any outInfo at this cell for same line (maybe different turn indices)
                for (int t=0; t<Tdim && !foundNext; ++t) {
                    for (int d=0; d<4 && !foundNext; ++d) {
                        int v = getCellVar(nx, ny, line, d, t);
                        if (trueVars.count(v)) { dir = d; foundNext = true; break; }
                    }
                }
            }

            if (!foundNext) {
                // No outgoing arrow found at this cell for this line -> cannot continue
                failed = true;
                break;
            }

            // advance
            curx = nx; cury = ny;
        } // end walk

        if (failed) {
            // produce best-effort: output what we have then 0
            string out = "";
            if (!path.empty()) out = path + " 0";
            else out = "0";
            metroLines[line] = out;
        } else {
            if (curx == tx && cury == ty) {
                // we reached target
                if (!path.empty()) metroLines[line] = path + " 0";
                else metroLines[line] = "0";
            } else {
                // didn't reach end due to stepLimit
                if (!path.empty()) metroLines[line] = path + " 0";
                else metroLines[line] = "0";
            }
        }
    } // end per-line loop

    // --- Write .metromap ---
    ofstream mout(metroMapFile);
    if (!mout) {
        cerr << "Cannot open " << metroMapFile << " for writing\n";
        return 1;
    }
    // If any line is "0" alone but overall solution could be valid; specification: if unsat->single 0. Here we produce per-line rows
    for (int i = 0; i < K; ++i) {
        mout << metroLines[i] << '\n';
    }
    mout.close();

    // --- Write .grid as matrix of integers and '.' for empty ---
    ofstream gout(gridFile);
    if (!gout) {
        cerr << "Cannot open " << gridFile << " for writing\n";
        return 1;
    }

    for (int y = 0; y < M; ++y) {
        for (int x = 0; x < N; ++x) {
            if (x) gout << ' ';
            if (finalOccupant[y][x] == -1) gout << '.';
            else gout << finalOccupant[y][x];
        }
        gout << '\n';
    }
    gout.close();

    // --- Print a console-friendly grid with starts (S) and ends (E) markers and numbers ---
    cout << "Grid (" << N << "x" << M << ") - '.' empty, numbers=line index, S=start, E=end\n";
    for (int y = 0; y < M; ++y) {
        for (int x = 0; x < N; ++x) {
            string out;
            bool printed = false;
            for (int l = 0; l < K; ++l) {
                if (rails[l].sx == x && rails[l].sy == y) {
                    // start
                    if (printed) cout << ' ';
                    cout << 'S' << l;
                    printed = true;
                    break;
                }
                if (rails[l].ex == x && rails[l].ey == y) {
                    if (printed) cout << ' ';
                    cout << 'E' << l;
                    printed = true;
                    break;
                }
            }
            if (!printed) {
                if (finalOccupant[y][x] == -1) cout << " . ";
                else {
                    // print line index padded
                    cout << setw(2) << finalOccupant[y][x] << ' ';
                }
            }
            if (x < N-1) cout << ' ';
        }
        cout << '\n';
    }

    cout << "Wrote: " << metroMapFile << " and " << gridFile << "\n";
    return 0;
}
