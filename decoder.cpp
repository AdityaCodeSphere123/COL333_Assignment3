#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <sstream>
#include <algorithm>
#include <unordered_set>

using namespace std;

// Structure to hold input data
struct Input {
    int N, M, K, J;
    vector<pair<int, int>> starts;
    vector<pair<int, int>> ends;
};

// Grid dimensions and line/turn counts
int N, M, K, J;

// --- Variable Mapping (Must match encoder.cpp) ---
int num_vars_per_edge_type;
int hr_base, hl_base, vd_base, vu_base, p_base;

void setup_var_map() {
    num_vars_per_edge_type = N * M * K * (J + 1);
    hr_base = 1;
    hl_base = hr_base + num_vars_per_edge_type;
    vd_base = hl_base + num_vars_per_edge_type;
    vu_base = vd_base + num_vars_per_edge_type;
    p_base = vu_base + num_vars_per_edge_type;
}

int edge_var_offset(int x, int y, int k, int t) {
    return k * (N * M * (J + 1)) + y * (N * (J + 1)) + x * (J + 1) + t;
}

int hr_var(int x, int y, int k, int t) { return hr_base + edge_var_offset(x, y, k, t); }
int hl_var(int x, int y, int k, int t) { return hl_base + edge_var_offset(x, y, k, t); }
int vd_var(int x, int y, int k, int t) { return vd_base + edge_var_offset(x, y, k, t); }
int vu_var(int x, int y, int k, int t) { return vu_base + edge_var_offset(x, y, k, t); }


int main(int argc, char* argv[]) {
    if (argc != 2) {
        cerr << "Usage: ./decoder <testcase>" << endl;
        return 1;
    }

    string basename = argv[1];
    string city_file = basename + ".city";
    string satoutput_file = basename + ".satoutput";
    string metromap_file = basename + ".metromap";

    // Read city file for dimensions and start/end points
    ifstream city_infile(city_file);
    if (!city_infile.is_open()) {
        cerr << "Error: Could not open file " << city_file << endl;
        return 1;
    }
    Input input;
    int scenario, P;
    city_infile >> scenario;
    city_infile >> input.N >> input.M >> input.K >> input.J;
    if (scenario == 2) city_infile >> P;

    N = input.N; M = input.M; K = input.K; J = input.J;
    setup_var_map(); // Initialize variable mapping based on grid params

    for (int i = 0; i < K; ++i) {
        int sx, sy, ex, ey;
        city_infile >> sx >> sy >> ex >> ey;
        input.starts.push_back({sx, sy});
        input.ends.push_back({ex, ey});
    }
    city_infile.close();

    // Read SAT solver output
    ifstream sat_infile(satoutput_file);
     if (!sat_infile.is_open()) {
        cerr << "Error: Could not open file " << satoutput_file << endl;
        return 1;
    }
    string status;
    getline(sat_infile, status);

    ofstream map_outfile(metromap_file);
    if (!map_outfile.is_open()) {
        cerr << "Error: Could not open file " << metromap_file << endl;
        return 1;
    }

    if (status == "UNSAT") {
        map_outfile << "0" << endl;
        sat_infile.close();
        map_outfile.close();
        return 0;
    }

    // Use a hash set for efficient lookups of true variables
    unordered_set<int> model;
    int literal;
    while(sat_infile >> literal) {
        if(literal > 0) {
            model.insert(literal);
        }
    }
    sat_infile.close();

    // Reconstruct paths for each metro line
    for (int k = 0; k < K; ++k) {
        string path_str = "";
        pair<int, int> current_pos = input.starts[k];

        while (current_pos != input.ends[k]) {
            int cx = current_pos.first;
            int cy = current_pos.second;
            bool found_next_step = false;

            for (int t = 0; t <= J; ++t) {
                // Check Right
                if (cx < N - 1 && model.count(hr_var(cx, cy, k, t))) {
                    path_str += "R";
                    current_pos = {cx + 1, cy};
                    found_next_step = true;
                    break;
                }
                // Check Left
                if (cx > 0 && model.count(hl_var(cx, cy, k, t))) {
                    path_str += "L";
                    current_pos = {cx - 1, cy};
                    found_next_step = true;
                    break;
                }
                // Check Down
                if (cy < M - 1 && model.count(vd_var(cx, cy, k, t))) {
                    path_str += "D";
                    current_pos = {cx, cy + 1};
                    found_next_step = true;
                    break;
                }
                // Check Up
                if (cy > 0 && model.count(vu_var(cx, cy, k, t))) {
                    path_str += "U";
                    current_pos = {cx, cy - 1};
                    found_next_step = true;
                    break;
                }
            }
             if (!found_next_step) {
                // This should not happen in a valid SAT solution
                cerr << "Error: Path reconstruction failed for line " << k << " at (" << cx << "," << cy << ")" << endl;
                break;
            }
        }
        map_outfile << path_str << "0" << endl;
    }

    map_outfile.close();

    return 0;
}

