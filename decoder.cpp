#include <iostream>
#include <fstream>
#include <vector>
#include <map>
#include <set>
#include <sstream>
#include <algorithm>

using namespace std;

// Global Variables
int N, M, K, J, P, scenario;
vector<pair<int,int>> start_cells;
vector<pair<int,int>> end_cells;
vector<pair<int,int>> popular_cells;
set<pair<int,int>> terminal_cells;
map<int, bool> assignment;
vector<vector<int>> grid;  // Grid to store which line passes through each cell (-1 = empty)

// Variable encoding functions (same as encoder)
int is_occupied(int r, int c, int k) {
    return 1 + k*N*M + r*N + c;
}

int is_turn(int r, int c, int k) {
    return K*N*M + 1 + k*N*M + r*N + c;
}

int count_turn(int r, int c, int k, int p) {
    return 2*K*N*M + 1 + p*K*N*M + k*N*M + r*N + c;
}

// Read the SAT output file
bool read_sat_output(string filename) {
    ifstream infile(filename);
    if (!infile.is_open()) {
        cerr << "Error: Could not open file " << filename << endl;
        return false;
    }
    
    string line;
    getline(infile, line);
    
    if (line == "UNSAT") {
        return false;
    }
    
    // Read the variable assignments
    int var;
    while (infile >> var) {
        if (var == 0) break;
        assignment[abs(var)] = (var > 0);
    }
    
    infile.close();
    return true;
}

// Build the grid from SAT solution
void build_grid() {
    grid.assign(M, vector<int>(N, -1));
    
    for (int r = 0; r < M; r++) {
        for (int c = 0; c < N; c++) {
            for (int k = 0; k < K; k++) {
                int var = is_occupied(r, c, k);
                if (assignment[var]) {
                    grid[r][c] = k;
                }
            }
        }
    }
}

// Print the grid for visualization
void print_grid() {
    cout << "\n=== Metro Map Grid ===" << endl;
    cout << "  ";
    for (int c = 0; c < N; c++) {
        cout << c << " ";
    }
    cout << endl;
    
    for (int r = 0; r < M; r++) {
        cout << r << " ";
        for (int c = 0; c < N; c++) {
            if (grid[r][c] == -1) {
                cout << ". ";
            } else {
                cout << grid[r][c] << " ";
            }
        }
        cout << endl;
    }
    
    // Print legend
    cout << "\nLegend:" << endl;
    for (int k = 0; k < K; k++) {
        cout << "Line " << k << ": (" << start_cells[k].second << "," << start_cells[k].first 
             << ") -> (" << end_cells[k].second << "," << end_cells[k].first << ")" << endl;
    }
    
    if (scenario == 2 && P > 0) {
        cout << "\nPopular cells: ";
        for (auto& p : popular_cells) {
            cout << "(" << p.second << "," << p.first << ") ";
        }
        cout << endl;
    }
    cout << endl;
}

// Find the path for a given metro line k
vector<char> find_path(int k) {
    vector<char> path;
    
    int sr = start_cells[k].first;
    int sc = start_cells[k].second;
    int er = end_cells[k].first;
    int ec = end_cells[k].second;
    
    // BFS/DFS to reconstruct path
    vector<vector<bool>> visited(M, vector<bool>(N, false));
    vector<pair<int,int>> path_cells;
    
    // Start from the start cell
    int curr_r = sr;
    int curr_c = sc;
    path_cells.push_back({curr_r, curr_c});
    visited[curr_r][curr_c] = true;
    
    // Follow the path until we reach the end
    while (curr_r != er || curr_c != ec) {
        // Find the next cell (should have exactly one unvisited neighbor for line k)
        bool found = false;
        
        // Check all 4 directions
        vector<pair<int,int>> directions = {{-1,0}, {1,0}, {0,-1}, {0,1}};
        
        for (auto& dir : directions) {
            int nr = curr_r + dir.first;
            int nc = curr_c + dir.second;
            
            if (nr >= 0 && nr < M && nc >= 0 && nc < N && 
                !visited[nr][nc] && grid[nr][nc] == k) {
                
                // Move to this cell
                path_cells.push_back({nr, nc});
                visited[nr][nc] = true;
                found = true;
                
                curr_r = nr;
                curr_c = nc;
                break;
            }
        }
        
        if (!found) {
            cerr << "Error: Path reconstruction failed for line " << k << endl;
            break;
        }
    }
    
    // Convert path cells to directions
    for (int i = 1; i < path_cells.size(); i++) {
        int dr = path_cells[i].first - path_cells[i-1].first;
        int dc = path_cells[i].second - path_cells[i-1].second;
        
        if (dr == -1) path.push_back('U');
        else if (dr == 1) path.push_back('D');
        else if (dc == -1) path.push_back('L');
        else if (dc == 1) path.push_back('R');
    }
    
    return path;
}

// Print detailed path information
void print_path_details(int k, vector<char>& path) {
    cout << "Line " << k << " path: ";
    
    int r = start_cells[k].first;
    int c = start_cells[k].second;
    
    cout << "(" << c << "," << r << ")";
    
    for (char dir : path) {
        if (dir == 'U') r--;
        else if (dir == 'D') r++;
        else if (dir == 'L') c--;
        else if (dir == 'R') c++;
        
        cout << " -> (" << c << "," << r << ")";
    }
    cout << endl;
    
    // Count turns
    int turns = 0;
    for (int i = 1; i < path.size(); i++) {
        if (path[i] != path[i-1]) {
            turns++;
        }
    }
    cout << "  Number of turns: " << turns << endl;
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        cerr << "Usage: ./decoder <testcase>" << endl;
        return 1;
    }
    
    string basename = argv[1];
    string city_file = basename + ".city";
    string satoutput_file = basename + ".satoutput";
    string metromap_file = basename + ".metromap";
    
    // Read city file
    ifstream cityfile(city_file);
    if (!cityfile.is_open()) {
        cerr << "Error: Could not open file " << city_file << endl;
        return 1;
    }
    
    cityfile >> scenario;
    
    if (scenario == 1) {
        cityfile >> N >> M >> K >> J;
    } else {
        cityfile >> N >> M >> K >> J >> P;
    }
    
    for (int i = 0; i < K; ++i) {
        int sx, sy, ex, ey;
        cityfile >> sy >> sx >> ey >> ex;
        start_cells.push_back({sx, sy});
        end_cells.push_back({ex, ey});
        terminal_cells.insert({sx, sy});
        terminal_cells.insert({ex, ey});
    }
    
    if (scenario == 2) {
        for (int i = 0; i < P; ++i) {
            int px, py;
            cityfile >> px >> py;
            popular_cells.push_back({px, py});
        }
    }
    
    cityfile.close();
    
    // Read SAT output
    if (!read_sat_output(satoutput_file)) {
        // UNSAT case
        ofstream outfile(metromap_file);
        if (!outfile.is_open()) {
            cerr << "Error: Could not open file " << metromap_file << endl;
            return 1;
        }
        outfile << "0" << endl;
        outfile.close();
        
        cout << "Problem is UNSATISFIABLE" << endl;
        return 0;
    }
    
    // Build grid from SAT solution
    build_grid();
    
    // Print the grid for visualization
    print_grid();
    
    // Find and output paths
    ofstream outfile(metromap_file);
    if (!outfile.is_open()) {
        cerr << "Error: Could not open file " << metromap_file << endl;
        return 1;
    }
    
    cout << "=== Path Details ===" << endl;
    
    for (int k = 0; k < K; k++) {
        vector<char> path = find_path(k);
        
        // Print to console for debugging
        print_path_details(k, path);
        
        // Write to output file
        for (char dir : path) {
            outfile << dir << " ";
        }
        outfile << "0" << endl;
    }
    
    outfile.close();
    
    // Verify constraints
    cout << "\n=== Constraint Verification ===" << endl;
    
    // Check if all popular cells are covered (for scenario 2)
    if (scenario == 2) {
        cout << "Popular cells coverage:" << endl;
        for (auto& p : popular_cells) {
            int r = p.first;
            int c = p.second;
            if (grid[r][c] != -1) {
                cout << "  Cell (" << c << "," << r << ") covered by line " << grid[r][c] << endl;
            } else {
                cout << "  ERROR: Cell (" << c << "," << r << ") NOT covered!" << endl;
            }
        }
    }
    
    cout << "\nOutput written to " << metromap_file << endl;
    
    return 0;
}