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

// --- New Variable Mapping ---
// We use directed edge variables with an associated turn count.
// The variable space is partitioned into 5 blocks:
// 1. HR: Rightward horizontal edges: (x,y) -> (x+1,y)
// 2. HL: Leftward horizontal edges:  (x,y) -> (x-1,y)
// 3. VD: Downward vertical edges:    (x,y) -> (x,y+1)
// 4. VU: Upward vertical edges:      (x,y) -> (x,y-1)
// 5. P:  Cell occupancy (auxiliary): line k occupies (x,y)

int num_vars_per_edge_type;
int hr_base, hl_base, vd_base, vu_base, p_base;
int total_variables;

void setup_var_map() {
    // Size of one edge block, e.g., all HR variables for all cells, lines, and turns.
    num_vars_per_edge_type = N * M * K * (J + 1);
    hr_base = 1;
    hl_base = hr_base + num_vars_per_edge_type;
    vd_base = hl_base + num_vars_per_edge_type;
    vu_base = vd_base + num_vars_per_edge_type;
    p_base = vu_base + num_vars_per_edge_type;
    total_variables = p_base + (N * M * K) - 1;
}

// Calculates the unique offset for a variable within its block.
int edge_var_offset(int x, int y, int k, int t) {
    return k * (N * M * (J + 1)) + y * (N * (J + 1)) + x * (J + 1) + t;
}

// Get the variable number for each directed edge type
int hr_var(int x, int y, int k, int t) { return hr_base + edge_var_offset(x, y, k, t); }
int hl_var(int x, int y, int k, int t) { return hl_base + edge_var_offset(x, y, k, t); }
int vd_var(int x, int y, int k, int t) { return vd_base + edge_var_offset(x, y, k, t); }
int vu_var(int x, int y, int k, int t) { return vu_base + edge_var_offset(x, y, k, t); }

// Get the variable number for the auxiliary cell occupancy variable
int p_var(int x, int y, int k) {
    return p_base + k * (N * M) + y * N + x;
}

// Helper to add a clause
void add_clause(const vector<int>& clause) {
    clauses.push_back(clause);
}


void create_constraints(const Input& input) {
    N = input.N; M = input.M; K = input.K; J = input.J;
    setup_var_map();

    for (int k = 0; k < K; ++k) {
        int sx = input.starts[k].first, sy = input.starts[k].second;
        int ex = input.ends[k].first,   ey = input.ends[k].second;

        // --- START & END NODE CONSTRAINTS ---
        vector<int> start_outgoing_t0;
        if (sx < N - 1) start_outgoing_t0.push_back(hr_var(sx, sy, k, 0));
        if (sx > 0)     start_outgoing_t0.push_back(hl_var(sx, sy, k, 0));
        if (sy < M - 1) start_outgoing_t0.push_back(vd_var(sx, sy, k, 0));
        if (sy > 0)     start_outgoing_t0.push_back(vu_var(sx, sy, k, 0));

        // Start node: Exactly one outgoing edge, with 0 turns.
        add_clause(start_outgoing_t0); // At least one
        for (size_t i = 0; i < start_outgoing_t0.size(); ++i) {
            for (size_t j = i + 1; j < start_outgoing_t0.size(); ++j) {
                add_clause({-start_outgoing_t0[i], -start_outgoing_t0[j]}); // At most one
            }
        }
        // No outgoing edges with > 0 turns from start
        for (int t = 1; t <= J; ++t) {
            if (sx < N - 1) add_clause({-hr_var(sx, sy, k, t)});
            if (sx > 0)     add_clause({-hl_var(sx, sy, k, t)});
            if (sy < M - 1) add_clause({-vd_var(sx, sy, k, t)});
            if (sy > 0)     add_clause({-vu_var(sx, sy, k, t)});
        }


        vector<int> end_incoming;
        for (int t = 0; t <= J; ++t) {
            if (ex < N - 1) end_incoming.push_back(hr_var(ex-1, ey, k, t));
            if (ex > 0)     end_incoming.push_back(hl_var(ex+1, ey, k, t));
            if (ey < M - 1) end_incoming.push_back(vd_var(ex, ey-1, k, t));
            if (ey > 0)     end_incoming.push_back(vu_var(ex, ey+1, k, t));
        }

        // End node: Exactly one incoming edge, with any valid turn count. No outgoing edges.
        add_clause(end_incoming); // At least one
        for (size_t i = 0; i < end_incoming.size(); ++i) {
            for (size_t j = i + 1; j < end_incoming.size(); ++j) {
                add_clause({-end_incoming[i], -end_incoming[j]}); // At most one
            }
        }
        // No outgoing from end
        for(int t=0; t<=J; ++t){
             if (ex < N - 1) add_clause({-hr_var(ex, ey, k, t)});
             if (ex > 0) add_clause({-hl_var(ex, ey, k, t)});
             if (ey < M - 1) add_clause({-vd_var(ex, ey, k, t)});
             if (ey > 0) add_clause({-vu_var(ex, ey, k, t)});
        }

        // --- INTERNAL NODE CONSTRAINTS (Flow Conservation & Turn Logic) ---
        for (int y = 0; y < M; ++y) {
            for (int x = 0; x < N; ++x) {
                if ((x == sx && y == sy) || (x == ex && y == ey)) continue;

                // Gather all possible incoming and outgoing edges for this cell
                vector<int> incoming, outgoing;
                vector<pair<int, int>> in_H, in_V, out_H, out_V;

                // Incoming Edges
                if (x > 0) for(int t=0; t<=J; ++t) { incoming.push_back(hr_var(x-1,y,k,t)); in_H.push_back({hr_var(x-1,y,k,t), t}); }
                if (x < N-1) for(int t=0; t<=J; ++t) { incoming.push_back(hl_var(x+1,y,k,t)); in_H.push_back({hl_var(x+1,y,k,t), t}); }
                if (y > 0) for(int t=0; t<=J; ++t) { incoming.push_back(vd_var(x,y-1,k,t)); in_V.push_back({vd_var(x,y-1,k,t), t}); }
                if (y < M-1) for(int t=0; t<=J; ++t) { incoming.push_back(vu_var(x,y+1,k,t)); in_V.push_back({vu_var(x,y+1,k,t), t}); }

                // Outgoing Edges
                if (x < N-1) for(int t=0; t<=J; ++t) { outgoing.push_back(hr_var(x,y,k,t)); out_H.push_back({hr_var(x,y,k,t), t}); }
                if (x > 0) for(int t=0; t<=J; ++t) { outgoing.push_back(hl_var(x,y,k,t)); out_H.push_back({hl_var(x,y,k,t), t}); }
                if (y < M-1) for(int t=0; t<=J; ++t) { outgoing.push_back(vd_var(x,y,k,t)); out_V.push_back({vd_var(x,y,k,t), t}); }
                if (y > 0) for(int t=0; t<=J; ++t) { outgoing.push_back(vu_var(x,y,k,t)); out_V.push_back({vu_var(x,y,k,t), t}); }

                // At most one incoming edge, at most one outgoing edge
                for (size_t i = 0; i < incoming.size(); ++i) for (size_t j = i + 1; j < incoming.size(); ++j) add_clause({-incoming[i], -incoming[j]});
                for (size_t i = 0; i < outgoing.size(); ++i) for (size_t j = i + 1; j < outgoing.size(); ++j) add_clause({-outgoing[i], -outgoing[j]});

                // If any edge comes in, exactly one must go out (and vice versa)
                for(int v_in : incoming) { vector<int> clause = {-v_in}; clause.insert(clause.end(), outgoing.begin(), outgoing.end()); add_clause(clause); }
                for(int v_out : outgoing) { vector<int> clause = {-v_out}; clause.insert(clause.end(), incoming.begin(), incoming.end()); add_clause(clause); }

                // Turn Propagation Logic
                // Case 1: Straight (H->H or V->V). Turn count must be identical.
                for(auto const& in : in_H) for(auto const& out : out_H) if(in.second != out.second) add_clause({-in.first, -out.first});
                for(auto const& in : in_V) for(auto const& out : out_V) if(in.second != out.second) add_clause({-in.first, -out.first});

                // Case 2: Turn (H->V or V->H). Turn count must increment by 1.
                for(auto const& in : in_H) for(auto const& out : out_V) if(in.second + 1 != out.second) add_clause({-in.first, -out.first});
                for(auto const& in : in_V) for(auto const& out : out_H) if(in.second + 1 != out.second) add_clause({-in.first, -out.first});
            }
        }
    }

    // --- CONSTRAINT 1: AT MOST ONE METRO LINE PER CELL ---
    for (int y = 0; y < M; ++y) {
        for (int x = 0; x < N; ++x) {
            for(int k_val = 0; k_val < K; ++k_val){
                // Define P_x,y,k_val as true if any edge leaves cell (x,y) for line k_val
                vector<int> outgoing_edges;
                for(int t=0; t<=J; ++t) {
                    if(x<N-1) outgoing_edges.push_back(hr_var(x,y,k_val,t));
                    if(x>0)   outgoing_edges.push_back(hl_var(x,y,k_val,t));
                    if(y<M-1) outgoing_edges.push_back(vd_var(x,y,k_val,t));
                    if(y>0)   outgoing_edges.push_back(vu_var(x,y,k_val,t));
                }

                // P_x,y,k_val <=> OR(outgoing_edges)
                vector<int> def_clause = {-p_var(x,y,k_val)};
                def_clause.insert(def_clause.end(), outgoing_edges.begin(), outgoing_edges.end());
                add_clause(def_clause);

                for(int edge : outgoing_edges){
                    add_clause({-edge, p_var(x,y,k_val)});
                }
            }
            
            // For any two lines k1, k2, they cannot both occupy cell (x,y)
            for (int k1 = 0; k1 < K; ++k1) {
                for (int k2 = k1 + 1; k2 < K; ++k2) {
                    add_clause({-p_var(x, y, k1), -p_var(x, y, k2)});
                }
            }
        }
    }

    // --- PART II: POPULAR CELLS CONSTRAINT ---
    if (input.scenario == 2) {
        for (const auto& cell : input.popular_cells) {
            vector<int> popular_clause;
            for (int k_val = 0; k_val < K; ++k_val) {
                popular_clause.push_back(p_var(cell.first, cell.second, k_val));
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

    ofstream outfile(satinput_file);
    if (!outfile.is_open()) {
        cerr << "Error: Could not open file " << satinput_file << endl;
        return 1;
    }

    outfile << "p cnf " << total_variables << " " << clauses.size() << endl;
    for (const auto& clause : clauses) {
        for (int literal : clause) {
            outfile << literal << " ";
        }
        outfile << "0" << endl;
    }
    outfile.close();

    return 0;
}

