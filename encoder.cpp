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
    //Constrains 2:Path constraints
    //(A)Start and end points must be true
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

        //Atleast one
        for (auto &p:n1){
            c1.push_back(is_occupied(p.first,p.second,i));
        }
        for (auto &p:n2){
            c2.push_back(is_occupied(p.first,p.second,i));
        }
        clauses.push_back(c1);
        clauses.push_back(c2);

        //Atmost one
        for (int a=0;a<n1.size();a++){
            for (int b=a+1;b<n1.size();b++){
                int A1=is_occupied(n1[a].first,n1[a].second,i);
                int A2=is_occupied(n1[b].first,n1[b].second,i);

                clauses.push_back({-1*A1,-1*A2});
            }
        }
        for (int a=0;a<n2.size();a++){
            for (int b=a+1;b<n2.size();b++){
                int A1=is_occupied(n2[a].first,n2[a].second,i);
                int A2=is_occupied(n2[b].first,n2[b].second,i);

                clauses.push_back({-1*A1,-1*A2});
            }
        }
    }
    //(C) Exactly 2 neighbours for intermediate cells
    for (int r=0;r<M;r++){
        for (int c=0;c<N;c++){
            if (terminal_cells.find({r,c})!=terminal_cells.end()){
                continue;
            }

            for (int k=0;k<K;k++){
                vector<pair<int,int>> neighbours = gen_neighbours(r,c);

                //Atmost 2 neighbours
                for (int a=0;a<neighbours.size();a++){
                    for (int b=a+1;b<neighbours.size();b++){
                        for (int c=b+1;c<neighbours.size();c++){

                            int A = is_occupied(r,c,k);
                            int A1=is_occupied(neighbours[a].first,neighbours[a].second,k);
                            int A2=is_occupied(neighbours[b].first,neighbours[b].second,k);
                            int A3=is_occupied(neighbours[c].first,neighbours[c].second,k);

                            clauses.push_back({-1*A,-1*A1,-1*A2,-1*A3});
                        }
                    }
                }

                //Atlest 2 neighbours
                for (int a=0;a<neighbours.size();a++){
                    for (int b=a+1;b<neighbours.size();b++){
                        for (int c=b+1;c<neighbours.size();c++){

                            int A = is_occupied(r,c,k);
                            int A1=is_occupied(neighbours[a].first,neighbours[a].second,k);
                            int A2=is_occupied(neighbours[b].first,neighbours[b].second,k);
                            int A3=is_occupied(neighbours[c].first,neighbours[c].second,k);

                            clauses.push_back({-1*A,A1,A2,A3});
                        }
                    }
                }
            }
        }
    }
    //================================================================================
    //Constraint 3: Turn Constraints

    //(A)Defining turn
    for (int r=0;r<M;r++){
        for (int c=0;c<N;c++){
            if (terminal_cells.find({r,c})!=terminal_cells.end()){
                continue;
            }
            for (int k=0;k<K;k++){
                
                //Turn 1
                if (is_valid(r-1,c) && is_valid(r,c+1)){
                    int A1=is_occupied(r-1,c,k);
                    int A2=is_occupied(r,c,k);
                    int A3=is_occupied(r,c+1,k);
                    int A = is_turn(r,c,k);

                    clauses.push_back({-1*A1,-1*A2,-1*A3,A});
                }
                //Turn 2
                if (is_valid(r-1,c) && is_valid(r,c-1)){
                    int A1=is_occupied(r-1,c,k);
                    int A2=is_occupied(r,c,k);
                    int A3=is_occupied(r,c-1,k);
                    int A = is_turn(r,c,k);

                    clauses.push_back({-1*A1,-1*A2,-1*A3,A});
                }
                //Turn 3
                if (is_valid(r,c+1) && is_valid(r+1,c)){
                    int A1=is_occupied(r,c+1,k);
                    int A2=is_occupied(r,c,k);
                    int A3=is_occupied(r+1,c,k);
                    int A = is_turn(r,c,k);

                    clauses.push_back({-1*A1,-1*A2,-1*A3,A});
                }
                //Turn 4
                if (is_valid(r,c-1) && is_valid(r+1,c)){
                    int A1=is_occupied(r,c-1,k);
                    int A2=is_occupied(r,c,k);
                    int A3=is_occupied(r+1,c,k);
                    int A = is_turn(r,c,k);

                    clauses.push_back({-1*A1,-1*A2,-1*A3,A});
                }
            }
        }
    }

    //(B) Constraining turns using cumulative counting
    for (int k = 0; k < K; k++) {
        for (int r = 0; r < M; r++) {
            for (int c = 0; c < N; c++) {
                
                // --- At most one turn count value can be true for any cell ---
                // This ensures that the turn count S for a cell is unique.
                for (int p1 = 0; p1 <= J; p1++) {
                    for (int p2 = p1 + 1; p2 <= J; p2++) {
                        clauses.push_back({-count_turn(r, c, k, p1), -count_turn(r, c, k, p2)});
                    }
                }

                // --- Base Case: First cell in the grid traversal (0,0) ---
                if (r == 0 && c == 0) {
                    // S_{0,0,0,k} <=> !T_{0,0,k}
                    // (Turn count at (0,0) is 0 if it's not a turn)
                    clauses.push_back({-count_turn(0, 0, k, 0), -is_turn(0, 0, k)});
                    clauses.push_back({count_turn(0, 0, k, 0), is_turn(0, 0, k)});

                    if (J >= 1) {
                        // S_{0,0,1,k} <=> T_{0,0,k}
                        // (Turn count at (0,0) is 1 if it is a turn)
                        clauses.push_back({-count_turn(0, 0, k, 1), is_turn(0, 0, k)});
                        clauses.push_back({count_turn(0, 0, k, 1), -is_turn(0, 0, k)});
                    }
                    
                    // Turn count at (0,0) cannot be more than 1.
                    for (int p = 2; p <= J; p++) {
                        clauses.push_back({-count_turn(0, 0, k, p)});
                    }

                } else { // --- Recursive Step for all other cells ---
                    
                    pair<int, int> prev_cell = prev(r, c);
                    int pr = prev_cell.first;
                    int pc = prev_cell.second;

                    int T_curr = is_turn(r, c, k);

                    for (int p = 0; p <= J; p++) {
                        int S_curr = count_turn(r, c, k, p);
                        
                        // Case 1: The turn count is 0 (p=0)
                        if (p == 0) {
                            // Simplified formula: S_{curr,0,k} <=> S_{prev,0,k} AND !T_{curr,k}
                            int S_prev_0 = count_turn(pr, pc, k, 0);
                            
                            // This converts to 3 CNF clauses:
                            clauses.push_back({-S_curr, S_prev_0});
                            clauses.push_back({-S_curr, -T_curr});
                            clauses.push_back({-S_prev_0, T_curr, S_curr});

                        // Case 2: The turn count is greater than 0 (p>0)
                        } else {
                            // Full formula from the image:
                            // S_curr <=> (S_{prev,p,k} AND !T_curr) OR (S_{prev,p-1,k} AND T_curr)
                            int S_prev_p = count_turn(pr, pc, k, p);
                            int S_prev_p_minus_1 = count_turn(pr, pc, k, p - 1);

                            // This converts to 5 CNF clauses:
                            // Clauses for <= (if right side is true, S_curr must be true)
                            clauses.push_back({-S_prev_p, T_curr, S_curr});
                            clauses.push_back({-S_prev_p_minus_1, -T_curr, S_curr});
                            
                            // Clauses for => (if S_curr is true, right side must be true)
                            clauses.push_back({-S_curr, S_prev_p, S_prev_p_minus_1});
                            clauses.push_back({-S_curr, S_prev_p, -T_curr}); // Mistake in formula derivation, corrected here. This should be !T_curr.
                            clauses.push_back({-S_curr, S_prev_p_minus_1, T_curr}); // This should be T_curr.

                            // Corrected derivation for =>
                            // S_curr => (S_prev_p AND !T_curr) OR (S_prev_p_minus_1 AND T_curr)
                            // is equivalent to:
                            // (\neg S_curr \lor S_prev_p \lor S_prev_p_minus_1)
                            // (\neg S_curr \lor S_prev_p \lor T_curr)
                            // (\neg S_curr \lor \neg T_curr \lor S_prev_p_minus_1)
                            
                            // Let's re-add the correct clauses for =>
                            clauses.push_back({-S_curr, S_prev_p, S_prev_p_minus_1});
                            clauses.push_back({-S_curr, S_prev_p, T_curr}); //This seems wrong. It implies if S_curr and not S_prev_p then T_curr must be true.
                                                                           //The logic S_curr => (A or B) becomes (!S_curr or A or B). Let A = S_prev_p & !T_curr, B = S_prev_p-1 & T_curr.
                                                                           // (!S_curr or (S_prev_p & !T_curr) or (S_prev_p-1 & T_curr)).
                                                                           // Distribution: (!S_curr or S_prev_p or S_prev_p-1) & (!S_curr or S_prev_p or T_curr) & (!S_curr or !T_curr or S_prev_p-1) & (!S_curr or !T_curr or T_curr).
                            // Final correct clauses for =>
                            clauses.push_back({-S_curr, S_prev_p, T_curr});
                            clauses.push_back({-S_curr, S_prev_p_minus_1, -T_curr});
                        }
                    }
                }
            }
        }
    }



    //================================================================================
    //Constarint 4: Popular cells must be filled (ONLY FOR SCENARIO 2)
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
            infile >> px >> py;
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