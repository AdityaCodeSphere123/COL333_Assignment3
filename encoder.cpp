#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <sstream>

using namespace std;

// Structure to hold input data
struct Input {
    int N, M, K, J;
    vector<pair<int, int>> starts;
    vector<pair<int, int>> ends;
    int scenario;
    int P = 0;
    vector<pair<int, int>> popular_cells;
};

// Global vector to store all clauses
vector<vector<int>> clauses;

// Grid dimensions and line/turn counts
int N, M, K, J;

// Variable mapping functions
// P_x,y,k: Metro line k passes through cell (x, y)
int p_var(int x, int y, int k) {
    return 1 + k * (N * M) + y * N + x;
}

// H_x,y,k: Horizontal segment for line k from (x, y) to (x+1, y)
int h_var(int x, int y, int k) {
    return 1 + K * N * M + k * ( (N - 1) * M) + y * (N - 1) + x;
}

// V_x,y,k: Vertical segment for line k from (x, y) to (x, y+1)
int v_var(int x, int y, int k) {
    return 1 + K * N * M + K * (N - 1) * M + k * (N * (M - 1)) + y * N + x;
}

// T_x,y,k: Line k makes a turn at (x,y)
int t_var(int x, int y, int k) {
     return 1 + K * N * M + K * (N - 1) * M + K * N * (M - 1) + k * (N * M) + y * N + x;
}

// Helper to add a clause
void add_clause(const vector<int>& clause) {
    clauses.push_back(clause);
}

// Generate combinations for at-most-k constraints
void combinations(int offset, int k_max, int n, vector<int>& current, vector<vector<int>>& result) {
    if (current.size() == k_max) {
        result.push_back(current);
        return;
    }
    if (offset >= n) {
        return;
    }
    current.push_back(offset);
    combinations(offset + 1, k_max, n, current, result);
    current.pop_back();
    combinations(offset + 1, k_max, n, current, result);
}


void create_constraints(const Input& input) {
    N = input.N;
    M = input.M;
    K = input.K;
    J = input.J;

    // Constraint 1: At most one metro line per cell
    for (int y = 0; y < M; ++y) {
        for (int x = 0; x < N; ++x) {
            for (int k1 = 0; k1 < K; ++k1) {
                for (int k2 = k1 + 1; k2 < K; ++k2) {
                    add_clause({-p_var(x, y, k1), -p_var(x, y, k2)});
                }
            }
        }
    }

    for (int k = 0; k < K; ++k) {
        // Constraint 2.1: Start and end points must be on the path
        add_clause({p_var(input.starts[k].first, input.starts[k].second, k)});
        add_clause({p_var(input.ends[k].first, input.ends[k].second, k)});

        for (int y = 0; y < M; ++y) {
            for (int x = 0; x < N; ++x) {
                bool is_start = (x == input.starts[k].first && y == input.starts[k].second);
                bool is_end = (x == input.ends[k].first && y == input.ends[k].second);

                // Define potential connecting segments
                vector<int> adjacent_edges;
                if (x > 0) adjacent_edges.push_back(h_var(x - 1, y, k)); // Left
                if (x < N - 1) adjacent_edges.push_back(h_var(x, y, k)); // Right
                if (y > 0) adjacent_edges.push_back(v_var(x, y - 1, k)); // Up
                if (y < M - 1) adjacent_edges.push_back(v_var(x, y, k)); // Down

                // Constraint 2.3: Path Flow and Connectivity
                if (is_start || is_end) {
                    // Start/End points must have degree 1
                    add_clause(adjacent_edges); // At least one
                    for (size_t i = 0; i < adjacent_edges.size(); ++i) {
                        for (size_t j = i + 1; j < adjacent_edges.size(); ++j) {
                            add_clause({-adjacent_edges[i], -adjacent_edges[j]}); // At most one
                        }
                    }
                } else {
                    // Internal points: degree 0 (if not on path) or 2 (if on path)
                    // If P_x,y,k is false, no edges can be active
                    for (int edge : adjacent_edges) {
                        add_clause({-p_var(x, y, k), -edge});
                    }

                    // If P_x,y,k is true, degree must be 2
                    // At most two: For any 3 edges, one must be false
                     if(adjacent_edges.size() >= 3){
                        for (size_t i = 0; i < adjacent_edges.size(); ++i) {
                            for (size_t j = i + 1; j < adjacent_edges.size(); ++j) {
                                for (size_t l = j + 1; l < adjacent_edges.size(); ++l) {
                                    add_clause({-p_var(x, y, k), -adjacent_edges[i], -adjacent_edges[j], -adjacent_edges[l]});
                                }
                            }
                        }
                    }
                    // At least two:
                    if(adjacent_edges.size() >= 2){
                         for (size_t i = 0; i < adjacent_edges.size(); ++i) {
                            vector<int> clause = {-p_var(x, y, k), adjacent_edges[i]};
                            for(size_t j = 0; j < adjacent_edges.size(); ++j){
                                if(i != j) clause.push_back(-adjacent_edges[j]);
                            }
                            add_clause(clause);
                        }
                    }
                }

                // Constraint 3.1: Defining a turn
                vector<int> horizontal_edges;
                if (x > 0) horizontal_edges.push_back(h_var(x-1,y,k));
                if (x < N-1) horizontal_edges.push_back(h_var(x,y,k));

                vector<int> vertical_edges;
                if (y > 0) vertical_edges.push_back(v_var(x,y-1,k));
                if (y < M-1) vertical_edges.push_back(v_var(x,y,k));

                if (!horizontal_edges.empty() && !vertical_edges.empty()) {
                    int turn_v = t_var(x, y, k);
                    // T_x,y,k <=> (any H_edge) AND (any V_edge)
                    // Simplified: Turn if one H and one V are present
                    // This is complex, a simpler proxy: if degree is 2 and edges are not colinear.
                    // A turn exists if a cell has one horizontal and one vertical segment.
                    // (H_left or H_right) and (V_up or V_down) => T
                    if (x > 0 && y > 0) add_clause({-h_var(x - 1, y, k), -v_var(x, y - 1, k), turn_v});
                    if (x > 0 && y < M - 1) add_clause({-h_var(x - 1, y, k), -v_var(x, y, k), turn_v});
                    if (x < N - 1 && y > 0) add_clause({-h_var(x, y, k), -v_var(x, y - 1, k), turn_v});
                    if (x < N - 1 && y < M - 1) add_clause({-h_var(x, y, k), -v_var(x, y, k), turn_v});
                }
            }
        }

        // Constraint 2.2: Linking path segments to cells
        for(int y = 0; y < M; ++y) {
            for(int x = 0; x < N - 1; ++x) {
                add_clause({-h_var(x, y, k), p_var(x, y, k)});
                add_clause({-h_var(x, y, k), p_var(x + 1, y, k)});
            }
        }
        for(int y = 0; y < M - 1; ++y) {
            for(int x = 0; x < N; ++x) {
                add_clause({-v_var(x, y, k), p_var(x, y, k)});
                add_clause({-v_var(x, y, k), p_var(x, y + 1, k)});
            }
        }

        // Constraint 3.2: Limiting the number of turns
        vector<int> turn_vars;
        for (int y = 0; y < M; ++y) {
            for (int x = 0; x < N; ++x) {
                turn_vars.push_back(t_var(x, y, k));
            }
        }

        if (turn_vars.size() > J) {
             vector<vector<int>> turn_combinations;
             vector<int> current_combination;
             combinations(0, J + 1, turn_vars.size(), current_combination, turn_combinations);

             for(const auto& combo : turn_combinations) {
                 vector<int> clause;
                 for(int index : combo) {
                     clause.push_back(-turn_vars[index]);
                 }
                 add_clause(clause);
             }
        }
    }

    // Part II: Popular cells constraint
    if (input.scenario == 2) {
        for (const auto& cell : input.popular_cells) {
            vector<int> popular_clause;
            for (int k = 0; k < K; ++k) {
                popular_clause.push_back(p_var(cell.first, cell.second, k));
            }
            add_clause(popular_clause);
        }
    }
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        cerr << "Usage: ./encoder <testcase>" << endl;
        return 1;
    }

    string basename = argv[1];
    string city_file = basename + ".city";
    string satinput_file = basename + ".satinput";

    ifstream infile(city_file);
    if (!infile.is_open()) {
        cerr << "Error: Could not open file " << city_file << endl;
        return 1;
    }

    Input input;
    infile >> input.scenario;
    infile >> input.N >> input.M >> input.K >> input.J;
    if (input.scenario == 2) {
        infile >> input.P;
    }

    for (int i = 0; i < input.K; ++i) {
        int sx, sy, ex, ey;
        infile >> sx >> sy >> ex >> ey;
        input.starts.push_back({sx, sy});
        input.ends.push_back({ex, ey});
    }

    if (input.scenario == 2) {
        for (int i = 0; i < input.P; ++i) {
            int px, py;
            infile >> px >> py;
            input.popular_cells.push_back({px, py});
        }
    }
    infile.close();

    create_constraints(input);

    int num_vars = K * N * M + K * (N - 1) * M + K * N * (M - 1) + K * N * M;

    ofstream outfile(satinput_file);
    if (!outfile.is_open()) {
        cerr << "Error: Could not open file " << satinput_file << endl;
        return 1;
    }

    outfile << "p cnf " << num_vars << " " << clauses.size() << endl;
    for (const auto& clause : clauses) {
        for (int literal : clause) {
            outfile << literal << " ";
        }
        outfile << "0" << endl;
    }
    outfile.close();

    return 0;
}
