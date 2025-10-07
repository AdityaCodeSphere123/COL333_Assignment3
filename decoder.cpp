#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <sstream>

using namespace std;

// --- Global Variables ---
// These will be read from the .city file
int N, M, K, J, P, scenario;
vector<pair<int, int>> start_cells;
vector<pair<int, int>> end_cells;

// This will store the SAT solver's variable assignments
vector<bool> assignments;

// --- Variable Mapping (MUST match encoder.cpp exactly) ---
int is_occupied(int r, int c, int k) {
    return 1 + k * N * M + r * N + c;
}

// --- Helper Functions ---
bool is_valid(int r, int c) {
    return (r >= 0 && c >= 0 && r < M && c < N);
}

// --- Main Function ---
int main(int argc, char* argv[]) {

    // 1. Check for correct command-line arguments
    if (argc != 2) {
        cerr << "Usage: ./decoder <testcase_basename>" << endl;
        return 1;
    }

    // 2. Construct file names from the base name
    string basename = argv[1];
    string city_file = basename + ".city";
    string satoutput_file = basename + ".satoutput";
    string metromap_file = basename + ".metromap";

    // 3. Open the output file for writing the final metro map
    ofstream map_out(metromap_file);
    if (!map_out.is_open()) {
        cerr << "Error: Could not open file for writing: " << metromap_file << endl;
        return 1;
    }

    // 4. Read the SAT solver's output
    ifstream sat_in(satoutput_file);
    if (!sat_in.is_open()) {
        cerr << "Error: Could not open file " << satoutput_file << endl;
        map_out.close();
        return 1;
    }

    string status;
    sat_in >> status;

    // 5. Handle the UNSAT case
    if (status == "UNSAT") {
        map_out << "0" << endl; // Output a single 0 as per the problem description
        sat_in.close();
        map_out.close();
        return 0;
    }

    // 6. Read the original problem description from the .city file
    ifstream city_in(city_file);
    if (!city_in.is_open()) {
        cerr << "Error: Could not open file " << city_file << endl;
        sat_in.close();
        map_out.close();
        return 1;
    }

    // Read problem parameters
    city_in >> scenario;
    if (scenario == 1) {
        city_in >> M >> N >> K >> J; // Corrected order to match encoder
    } else {
        city_in >> M >> N >> K >> J >> P; // Corrected order to match encoder
    }

    // Read start and end cells for each metro line
    for (int i = 0; i < K; ++i) {
        // CRITICAL: Match the encoder's input reading (y, x) -> (row, col)
        int sr, sc, er, ec;
        city_in >> sr >> sc >> er >> ec; 
        start_cells.push_back({sr, sc});
        end_cells.push_back({er, ec});
    }
    city_in.close(); // Done with the city file

    // 7. Parse the SAT variable assignments
    // Calculate total variables to size the vector correctly
    int TOTAL_VARS = 2 * N * M * K + (J + 1) * N * M * K;
    assignments.resize(TOTAL_VARS + 1, false);

    int var;
    while (sat_in >> var) {
        if (var > 0) {
            if (var <= TOTAL_VARS) {
                assignments[var] = true;
            }
        }
    }
    sat_in.close();

    // 8. Reconstruct and print the path for each metro line
    for (int k = 0; k < K; ++k) {
        string path_str = "";
        
        int current_r = start_cells[k].first;
        int current_c = start_cells[k].second;
        
        int end_r = end_cells[k].first;
        int end_c = end_cells[k].second;

        // CRITICAL FIX: Instead of a complex visited array, just track the previous cell.
        // This is sufficient because the SAT constraints guarantee a simple path.
        int prev_r = -1; // Sentinel value, won't match any valid cell
        int prev_c = -1;
        
        while (current_r != end_r || current_c != end_c) {
            // Define neighbor checks: Up, Down, Left, Right
            int dr[] = {-1, 1, 0, 0};
            int dc[] = {0, 0, -1, 1};
            char move_char[] = {'U', 'D', 'L', 'R'};

            bool found_next_step = false;
            for (int i = 0; i < 4; ++i) {
                int nr = current_r + dr[i];
                int nc = current_c + dc[i];

                // Check if neighbor is valid, is NOT the previous cell, and is occupied
                if (is_valid(nr, nc) && (nr != prev_r || nc != prev_c)) {
                    int var_id = is_occupied(nr, nc, k);
                    if (assignments[var_id]) {
                        // This is the next cell in the path
                        path_str += move_char[i];
                        
                        // Update state for the next iteration
                        prev_r = current_r;
                        prev_c = current_c;
                        current_r = nr;
                        current_c = nc;

                        found_next_step = true;
                        break; // Exit neighbor check and move to the next path segment
                    }
                }
            }
            if (!found_next_step) {
                 // This block should ideally not be reached if the SAT solution is valid.
                 // It acts as a failsafe to prevent a true infinite loop.
                 cerr << "Error: Path reconstruction is stuck for line " << k << " at (" 
                      << current_r << "," << current_c << ")" << endl;
                 break; 
            }
        }
        
        // Write the reconstructed path for line k to the output file
        map_out << path_str << "0" << endl;
    }

    map_out.close();
    return 0;
}