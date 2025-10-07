#include <iostream>
#include <fstream>
#include <set>
#include <vector>

using namespace std;

//Global Variables
int N,M,K,J,P,scenario;

vector <pair<int,int>> start_cells;
vector <pair<int,int>> end_cells;
vector <pair<int,int>> popular_cells;
vector<vector<int>> clauses;
vector<pair<int,int>> dr {{-1,0},{1,0},{0,-1},{0,1}};
set<pair<int,int>> terminal_cells;

//(x,y) is occupied by k
int is_occupied (int r,int c,int k){
    return 1 + k*N*M + r*N + c;
}

//Turn variable for (x,y,k)
int is_turn (int r,int c,int k){
    return K*N*M + 1 + k*N*M + r*N +c;
}

//Count turn variable (r,c,k,p)
int count_turn (int r,int c,int k,int p){
    return 2*K*N*M + 1 + p*K*N*M + k*N*M + r*N +c;
}

bool is_valid (int r,int c){
    return (r>=0 && c>=0 && r<M && c<N);
}

vector<pair<int,int>>  gen_neighbours (int r,int c){
    vector<pair<int,int>> neighbours;

    for (auto p:dr){
        int nr=r+p.first;
        int nc=c+p.second;

        if (is_valid(nr,nc)){
            neighbours.push_back({nr,nc});
        }
    }

    return neighbours;
}

pair<int,int> prev (int r,int c){
    if (c==0){
        return {r-1,N-1};
    }else{
        return {r,c-1};
    }
}

//Generating 
void generate_constraints(){

    //================================================================
    //Constraint 1: At most one metro line in each cell
    for (int r=0;r<M;r++){
        for (int c=0;c<N;c++){
            for (int k1=0;k1<K;k1++){
                for (int k2=k1+1;k2<K;k2++){
                    
                    int Ak1 = is_occupied(r,c,k1);
                    int Ak2 = is_occupied(r,c,k2);

                    vector<int> clause = {-1*Ak1,-1*Ak2};
                    clauses.push_back(clause);
                }
            }
        }
    }

    //================================================================================
    //Constraint 2: Path constraints
    
    //(A) Start and end points must be true
    for (int i=0;i<K;i++){
        int sx=start_cells[i].first;
        int sy=start_cells[i].second;
        int ex=end_cells[i].first;
        int ey=end_cells[i].second;

        int Ak1 = is_occupied(sx,sy,i);
        int Ak2 = is_occupied(ex,ey,i);

        vector<int> c1 = {Ak1};
        vector<int> c2 = {Ak2};

        clauses.push_back(c1);
        clauses.push_back(c2);
    }

    //(B) Exactly one neighbour for start/end cells
    for (int i=0;i<K;i++){
        int sx=start_cells[i].first;
        int sy=start_cells[i].second;
        int ex=end_cells[i].first;
        int ey=end_cells[i].second;

        vector<pair<int,int>> n1 = gen_neighbours(sx,sy);
        vector<pair<int,int>> n2 = gen_neighbours(ex,ey);

        vector<int> c1;
        vector<int> c2;

        // At least one neighbor for start cell
        for (auto &p:n1){
            c1.push_back(is_occupied(p.first,p.second,i));
        }
        clauses.push_back(c1);

        // At least one neighbor for end cell
        for (auto &p:n2){
            c2.push_back(is_occupied(p.first,p.second,i));
        }
        clauses.push_back(c2);

        // At most one neighbor for start cell
        for (int a=0;a<n1.size();a++){
            for (int b=a+1;b<n1.size();b++){
                int A1=is_occupied(n1[a].first,n1[a].second,i);
                int A2=is_occupied(n1[b].first,n1[b].second,i);
                clauses.push_back({-1*A1,-1*A2});
            }
        }
        
        // At most one neighbor for end cell
        for (int a=0;a<n2.size();a++){
            for (int b=a+1;b<n2.size();b++){
                int A1=is_occupied(n2[a].first,n2[a].second,i);
                int A2=is_occupied(n2[b].first,n2[b].second,i);
                clauses.push_back({-1*A1,-1*A2});
            }
        }
    }

    
    
    //(C) Exactly 2 neighbours for intermediate cells
    for (int r = 0; r < M; ++r) {
        for (int c = 0; c < N; ++c) {
            // Skip all start/end “terminal” cells
            if (terminal_cells.count({r,c})) continue;
            for (int k = 0; k < K; ++k) {
                int A = is_occupied(r,c,k);
                auto neighbours = gen_neighbours(r,c);
                int num = neighbours.size();
                // (1) At-most-two: forbid any 3 neighbors being true with A
                if (num >= 3) {
                    for (int i = 0; i < num; i++) {
                        for (int j = i+1; j < num; j++) {
                            for (int l = j+1; l < num; l++) {
                                int A1 = is_occupied(neighbours[i].first, neighbours[i].second, k);
                                int A2 = is_occupied(neighbours[j].first, neighbours[j].second, k);
                                int A3 = is_occupied(neighbours[l].first, neighbours[l].second, k);
                                clauses.push_back({-A, -A1, -A2, -A3});
                            }
                        }
                    }
                }
                // (2) At-least-two: depending on neighbor count
                if (num == 2) {
                    // Exactly 2 neighbors: both must be occupied if A is true
                    int A1 = is_occupied(neighbours[0].first, neighbours[0].second, k);
                    int A2 = is_occupied(neighbours[1].first, neighbours[1].second, k);
                    clauses.push_back({-A, A1});
                    clauses.push_back({-A, A2});
                } else if (num == 3) {
                    // 3 neighbors: at least 2 of the 3
                    int A1 = is_occupied(neighbours[0].first, neighbours[0].second, k);
                    int A2 = is_occupied(neighbours[1].first, neighbours[1].second, k);
                    int A3 = is_occupied(neighbours[2].first, neighbours[2].second, k);
                    clauses.push_back({-A, A1, A2});
                    clauses.push_back({-A, A1, A3});
                    clauses.push_back({-A, A2, A3});
                } else if (num == 4) {
                    // 4 neighbors: enforce at least 2 of 4 by skip-1 clauses
                    for (int skip = 0; skip < num; skip++) {
                        vector<int> clause = {-A};
                        for (int i = 0; i < num; i++) {
                            if (i != skip) {
                                clause.push_back(is_occupied(neighbours[i].first, neighbours[i].second, k));
                            }
                        }
                        clauses.push_back(clause);
                    }
                }
            }
        }
    }

    
    //================================================================================
    //================================================================================
//Constraint 3: Turn Constraints

    //(A) Defining turn - ALL 8 turn types
    for (int r=0;r<M;r++){
        for (int c=0;c<N;c++){
            // Skip terminal cells
            if (terminal_cells.find({r,c})!=terminal_cells.end()){
                continue;
            }
            
            for (int k=0;k<K;k++){
                
                // TURNS: All 8 L-shaped patterns
                
                // Turn 1: From top, going right
                if (is_valid(r-1,c) && is_valid(r,c+1)){
                    int A1=is_occupied(r-1,c,k);
                    int A2=is_occupied(r,c,k);
                    int A3=is_occupied(r,c+1,k);
                    int T = is_turn(r,c,k);
                    clauses.push_back({-A1,-A2,-A3,T});
                }
                
                // Turn 2: From top, going left
                if (is_valid(r-1,c) && is_valid(r,c-1)){
                    int A1=is_occupied(r-1,c,k);
                    int A2=is_occupied(r,c,k);
                    int A3=is_occupied(r,c-1,k);
                    int T = is_turn(r,c,k);
                    clauses.push_back({-A1,-A2,-A3,T});
                }
                
                // Turn 3: From bottom, going right
                if (is_valid(r+1,c) && is_valid(r,c+1)){
                    int A1=is_occupied(r+1,c,k);
                    int A2=is_occupied(r,c,k);
                    int A3=is_occupied(r,c+1,k);
                    int T = is_turn(r,c,k);
                    clauses.push_back({-A1,-A2,-A3,T});
                }
                
                // Turn 4: From bottom, going left
                if (is_valid(r+1,c) && is_valid(r,c-1)){
                    int A1=is_occupied(r+1,c,k);
                    int A2=is_occupied(r,c,k);
                    int A3=is_occupied(r,c-1,k);
                    int T = is_turn(r,c,k);
                    clauses.push_back({-A1,-A2,-A3,T});
                }
                
                // Turn 5: From right, going down
                if (is_valid(r,c+1) && is_valid(r+1,c)){
                    int A1=is_occupied(r,c+1,k);
                    int A2=is_occupied(r,c,k);
                    int A3=is_occupied(r+1,c,k);
                    int T = is_turn(r,c,k);
                    clauses.push_back({-A1,-A2,-A3,T});
                }
                
                // Turn 6: From right, going up
                if (is_valid(r,c+1) && is_valid(r-1,c)){
                    int A1=is_occupied(r,c+1,k);
                    int A2=is_occupied(r,c,k);
                    int A3=is_occupied(r-1,c,k);
                    int T = is_turn(r,c,k);
                    clauses.push_back({-A1,-A2,-A3,T});
                }
                
                // Turn 7: From left, going down
                if (is_valid(r,c-1) && is_valid(r+1,c)){
                    int A1=is_occupied(r,c-1,k);
                    int A2=is_occupied(r,c,k);
                    int A3=is_occupied(r+1,c,k);
                    int T = is_turn(r,c,k);
                    clauses.push_back({-A1,-A2,-A3,T});
                }
                
                // Turn 8: From left, going up
                if (is_valid(r,c-1) && is_valid(r-1,c)){
                    int A1=is_occupied(r,c-1,k);
                    int A2=is_occupied(r,c,k);
                    int A3=is_occupied(r-1,c,k);
                    int T = is_turn(r,c,k);
                    clauses.push_back({-A1,-A2,-A3,T});
                }
                
                // NO TURNS: Straight paths must NOT be turns
                
                // Horizontal straight
                if (is_valid(r,c-1) && is_valid(r,c+1)){
                    int A1=is_occupied(r,c-1,k);
                    int A2=is_occupied(r,c,k);
                    int A3=is_occupied(r,c+1,k);
                    int T = is_turn(r,c,k);
                    clauses.push_back({-A1,-A2,-A3,-T});
                }
                
                // Vertical straight
                if (is_valid(r-1,c) && is_valid(r+1,c)){
                    int A1=is_occupied(r-1,c,k);
                    int A2=is_occupied(r,c,k);
                    int A3=is_occupied(r+1,c,k);
                    int T = is_turn(r,c,k);
                    clauses.push_back({-A1,-A2,-A3,-T});
                }
            }
        }
    }

    // Replace the entire turn counting section (Part B) with this:

    //(B) Constraining turns using cumulative counting
    for (int k=0;k<K;k++){
        for (int r=0;r<M;r++){
            for (int c=0;c<N;c++){
                
                // IMPORTANT: Enforce mutual exclusivity of turn counts
                // At most one turn count value can be true for any cell
                for (int p1 = 0; p1 <= J; p1++) {
                    for (int p2 = p1 + 1; p2 <= J; p2++) {
                        clauses.push_back({-count_turn(r, c, k, p1), -count_turn(r, c, k, p2)});
                    }
                }
                
                if (r==0 && c==0){ //First cell
                    
                    // At (0,0): count is 0 if no turn, 1 if turn
                    int T = is_turn(0,0,k);
                    int S0 = count_turn(0,0,k,0);
                    
                    // S0 <=> !T
                    clauses.push_back({-T, -S0});
                    clauses.push_back({T, S0});
                    
                    if (J>=1){
                        int S1 = count_turn(0,0,k,1);
                        // S1 <=> T
                        clauses.push_back({T, -S1});
                        clauses.push_back({-T, S1});
                    }
                    
                    // Turn count at (0,0) cannot be more than 1
                    for (int p = 2; p <= J; p++) {
                        clauses.push_back({-count_turn(0, 0, k, p)});
                    }
                    
                }else if (r==M-1 && c==N-1){ //Last cell
                    
                    // CRITICAL FIX: At the last cell, one of 0..J must be true
                    vector<int> at_least_one_clause;
                    for (int j=0;j<=J;j++){
                        at_least_one_clause.push_back(count_turn(M-1,N-1,k,j));
                    }
                    clauses.push_back(at_least_one_clause);
                    
                    // AND explicitly forbid any count > J (this is the key fix!)
                    // This ensures we never exceed J turns
                    // Since we only have variables for counts 0 to J, this is already
                    // implicitly handled by not creating variables for counts > J
                    
                }else{ // Intermediate cells
                    
                    auto prev_cell = prev(r,c);
                    int pr = prev_cell.first;
                    int pc = prev_cell.second;
                    int T_curr = is_turn(r, c, k);
                    
                    for (int p = 0; p <= J; p++) {
                        int S_curr = count_turn(r, c, k, p);
                        
                        if (p == 0) {
                            // S_{curr,0} <=> (S_{prev,0} AND !T_curr)
                            int S_prev_0 = count_turn(pr, pc, k, 0);
                            
                            // Forward implication: S_curr => (S_prev_0 AND !T_curr)
                            clauses.push_back({-S_curr, S_prev_0});
                            clauses.push_back({-S_curr, -T_curr});
                            
                            // Backward implication: (S_prev_0 AND !T_curr) => S_curr
                            clauses.push_back({-S_prev_0, T_curr, S_curr});
                            
                        } else { // p > 0
                            // S_{curr,p} <=> (S_{prev,p} AND !T_curr) OR (S_{prev,p-1} AND T_curr)
                            int S_prev_p = count_turn(pr, pc, k, p);
                            int S_prev_p_minus_1 = count_turn(pr, pc, k, p - 1);
                            
                            // Backward implication (two cases lead to S_curr)
                            clauses.push_back({-S_prev_p, T_curr, S_curr});
                            clauses.push_back({-S_prev_p_minus_1, -T_curr, S_curr});
                            
                            // Forward implication (S_curr requires one of the two cases)
                            clauses.push_back({-S_curr, S_prev_p, S_prev_p_minus_1});
                            clauses.push_back({-S_curr, S_prev_p, T_curr});
                            clauses.push_back({-S_curr, -T_curr, S_prev_p_minus_1});
                        }
                    }
                    
                    // ADDITIONAL: Ensure at least one count is true for each cell
                    // This helps the SAT solver maintain consistency
                    vector<int> at_least_one;
                    for (int p = 0; p <= J; p++) {
                        at_least_one.push_back(count_turn(r, c, k, p));
                    }
                    clauses.push_back(at_least_one);
                }
            }
        }
    }
    //================================================================================
    //Constraint 4: Popular cells must be filled (ONLY FOR SCENARIO 2)
    if (scenario==2){
        for (auto p:popular_cells){
            vector <int> clause;

            int r=p.first;
            int c=p.second;

            for (int k=0;k<K;k++){
                int Ak = is_occupied(r,c,k);
                clause.push_back(Ak);
            }

            clauses.push_back(clause);
        }
    }
}

//Main
int main(int argc, char* argv[]) {

    //Reading input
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

    infile >> scenario;

    if (scenario==1){
        infile >> N >> M >> K >> J;
    }else{
        infile >> N >> M >> K >> J >> P;
    }

    for (int i = 0; i < K; ++i) {
        int sx, sy, ex, ey;
        infile >> sy >> sx >> ey >> ex;
        start_cells.push_back({sx, sy});
        end_cells.push_back({ex, ey});
        terminal_cells.insert({sx, sy});
        terminal_cells.insert({ex, ey});
    }

    if (scenario == 2) {
        for (int i = 0; i < P; ++i) {
            int px, py;
            infile >> py >> px;
            popular_cells.push_back({px, py});
        }
    }

    infile.close();

    //Generating clauses
    int TOTAL_VARS = 2*N*M*K + (J+1)*N*M*K;
    generate_constraints();

    //Input file for Minisat
    ofstream outfile(satinput_file);
    if (!outfile.is_open()) {
        cerr << "Error: Could not open file " << satinput_file << endl;
        return 1;
    }

    outfile << "p cnf " << TOTAL_VARS << " " << clauses.size() << endl;

    for (auto &clause : clauses) {
        for (auto &literal : clause) {
            outfile << literal << " ";
        }
        outfile << "0" << endl;
    }
    outfile.close();

    return 0;
}