#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <sstream>
#include <algorithm>

using namespace std;

// Grid dimensions and line count
int N, M, K;

// Variable mapping functions from encoder
int h_var(int x, int y, int k) {
    return 1 + K * N * M + k * ( (N - 1) * M) + y * (N - 1) + x;
}

int v_var(int x, int y, int k) {
    return 1 + K * N * M + K * (N - 1) * M + k * (N * (M - 1)) + y * N + x;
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

    // Read city file for dimensions and start/end points
    ifstream city_infile(city_file);
    if (!city_infile.is_open()) {
        cerr << "Error: Could not open file " << city_file << endl;
        return 1;
    }
    int scenario, J, P;
    city_infile >> scenario;
    city_infile >> N >> M >> K >> J;
    if (scenario == 2) city_infile >> P;

    vector<pair<int, int>> starts(K), ends(K);
    for (int i = 0; i < K; ++i) {
        city_infile >> starts[i].first >> starts[i].second >> ends[i].first >> ends[i].second;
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

    vector<int> model;
    int literal;
    while(sat_infile >> literal) {
        if(literal != 0) {
            model.push_back(literal);
        }
    }
    sat_infile.close();

    // Reconstruct paths
    for (int k = 0; k < K; ++k) {
        string path_str = "";
        pair<int, int> current_pos = starts[k];

        while (current_pos != ends[k]) {
            int cx = current_pos.first;
            int cy = current_pos.second;

            // Check Right
            if (cx < N - 1) {
                int var = h_var(cx, cy, k);
                if (find(model.begin(), model.end(), var) != model.end()) {
                    path_str += "R";
                    current_pos = {cx + 1, cy};
                    model.erase(remove(model.begin(), model.end(), var), model.end());
                    continue;
                }
            }
             // Check Left
            if (cx > 0) {
                 int var = h_var(cx - 1, cy, k);
                 if (find(model.begin(), model.end(), var) != model.end()) {
                    path_str += "L";
                    current_pos = {cx - 1, cy};
                    model.erase(remove(model.begin(), model.end(), var), model.end());
                    continue;
                }
            }
            // Check Down
            if (cy < M - 1) {
                 int var = v_var(cx, cy, k);
                 if (find(model.begin(), model.end(), var) != model.end()) {
                    path_str += "D";
                    current_pos = {cx, cy + 1};
                     model.erase(remove(model.begin(), model.end(), var), model.end());
                    continue;
                }
            }
            // Check Up
            if (cy > 0) {
                int var = v_var(cx, cy - 1, k);
                 if (find(model.begin(), model.end(), var) != model.end()) {
                    path_str += "U";
                    current_pos = {cx, cy - 1};
                     model.erase(remove(model.begin(), model.end(), var), model.end());
                    continue;
                }
            }
        }
        map_outfile << path_str << "0" << endl;
    }

    map_outfile.close();

    return 0;
}
