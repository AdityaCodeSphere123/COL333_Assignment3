#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <unordered_map>
using namespace std;

// Directions: 0=Up, 1=Right, 2=Down, 3=Left
struct MetroLine {
    vector<int> start;
    vector<int> end;
};

vector<vector<int>> city_grid;

int M_rows, N_cols, K_lines, J_turns;
int maxvar=0;

// Normal cell variables are represented as q(x,y,k,t,d)
int q(int x, int y, int k, int t, int d) {
    return 1 + (k * M_rows * N_cols * (J_turns + 2) * 4) +
           (x * M_rows * (J_turns + 2) * 4) +
           (y * (J_turns + 2) * 4) +     
           (t * 4) +
           d;
}

// we create separate variables for end cells, the end cell variable contain k,t and no d
// represented as e(k,t) because if k is known then x,y are known from the line definition

int e(int k, int t) {
    return 1 + (k * (J_turns + 2) * 4) + (t * 4) + (K_lines * M_rows * N_cols * (J_turns + 2) * 4);
}


// void sum_at_most_one(vector<int>vars,vector<vector<int>>&clauses){
//     if(vars.size()<=1)return;
//     if(vars.size()==2){
//         clauses.push_back({-vars[0],-vars[1]});
//         clauses.push_back({vars[1],-vars[0]});
//         clauses.push_back({vars[0],-vars[1]});
//         return;
//     }
//     vector<int>seqvars(vars.size());
//     for(int i=0;i<=vars.size()-1;i++){
//         maxvar++;
//         seqvars[i]=maxvar;
//     }
//     clauses.push_back({-vars[0],seqvars[0]});
//     clauses.push_back({-vars[vars.size()-1],-seqvars[vars.size()-2]});
//     for(int i=1;i<vars.size()-1;i++){
//         clauses.push_back({seqvars[i],-seqvars[i-1]});
//         clauses.push_back({-vars[i],seqvars[i]});
//         clauses.push_back({-vars[i],-seqvars[i-1]});
//     }
// }

// void sum_at_most_one(vector<int>vars,vector<vector<int>>&clauses) {
//     if (vars.size() <= 1) {
//         return;
//     }
//     for (int i = 0; i < vars.size(); i++) {
//         for (int j = i+1; j < vars.size(); j++) {
//             clauses.push_back({-vars[i],-vars[j]});
//         }
//     }
// }

int next_var() {
    return ++maxvar;
}


void sum_at_most_one(vector<int> vars, vector<vector<int>>& clauses) {
    if (vars.size() <= 1) return;
    if (vars.size() == 2) {
        clauses.push_back({-vars[0], -vars[1]});
        return;
    }

    vector<int> seqvars(vars.size() - 1);
    for (int i = 0; i < vars.size() - 1; i++) {
        seqvars[i] = next_var();  
    }

    clauses.push_back({-vars[0], seqvars[0]});
    for (int i = 1; i < vars.size() - 1; i++) {
        clauses.push_back({-vars[i], seqvars[i]});
        clauses.push_back({-seqvars[i-1], seqvars[i]});
        clauses.push_back({-vars[i], -seqvars[i-1]});
    }
    clauses.push_back({-vars.back(), -seqvars.back()});
}


void sum_at_least_one(vector<int>vars,vector<vector<int>>&clauses){
    if (vars.size()==0) {
        return;
    }
    clauses.push_back(vars);
}

void q_on_end_cells(vector<MetroLine>&lines,vector<vector<int>>&clauses) {
    for (int k = 0; k < K_lines; k++) {
        int ek0 = lines[k].end[0];
        int ek1 = lines[k].end[1];
        for (int d = 0; d < 4; d++) {
            for (int t = 0; t <= J_turns; t++) {
                for (int kk = 0; kk < K_lines; kk++) {
                        clauses.push_back({-q(ek0, ek1, kk, t, d)});
                }
            }
        }
    }
}


void normalcelluniqueness(vector<MetroLine>&lines,vector<vector<int>>&clauses) {
    for(int x=0;x<N_cols;x++){
        for(int y=0;y<M_rows;y++){
            if(city_grid[y][x]==1)continue;
            vector<int>qvars;
            for(int k=0;k<K_lines;k++){
                for(int t=0;t<=J_turns;t++){
                    for(int d=0;d<4;d++){
                        qvars.push_back(q(x,y,k,t,d));
                    }
                }
                for(int d=0;d<4;d++){
                    clauses.push_back({-q(x,y,k,J_turns+1,d)});
                }
            }
            sum_at_most_one(qvars,clauses);
        }
    }
    for(int k=0;k<K_lines;k++){
        clauses.push_back({-e(k,J_turns+1)});
    }
}



void endcelluniqueness(vector<MetroLine>&lines,vector<vector<int>>&clauses) {
    for(int k=0;k<K_lines;k++){
        vector<int>evars;
        for(int t=0;t<=J_turns;t++){
            evars.push_back(e(k,t));
        }
        sum_at_most_one(evars,clauses);
        sum_at_least_one(evars,clauses);
    }
}

// for ensuring that only 1 arrow of k line occupies start cell of k line at t=0
// and also that no other arrow is going inside start cell
void startcellconditions(vector<MetroLine>&lines,vector<vector<int>>&clauses) {
    // for uniqueness of start cell
    for(int k=0;k<K_lines;k++){
        int x=lines[k].start[0];
        int y=lines[k].start[1];
        vector<int>qvars0;
        if ( x+1 < N_cols && city_grid[y][x+1]!=1) {
            qvars0.push_back(q(x,y,k,0,1));
        } 
        if (x-1 >= 0 && city_grid[y][x-1]!=1) {
            qvars0.push_back(q(x,y,k,0,3));
        }
        if ( y+1 < M_rows && city_grid[y+1][x]!=1) {
            qvars0.push_back(q(x,y,k,0,2));
        } 
        if (y-1 >= 0 && city_grid[y-1][x]!=1) {
            qvars0.push_back(q(x,y,k,0,0));
        }

        sum_at_least_one(qvars0,clauses);
        sum_at_most_one(qvars0,clauses);

        // for ensuring that t=0 at start cell
        for(int t=1;t<=J_turns;t++){
            for(int d=0;d<4;d++){
                clauses.push_back({-q(x,y,k,t,d)});
            }
        }

        // for ensuring that no arrow goes inside start cell
        for(int kk=0;kk<K_lines;kk++){
            for(int t=0;t<=J_turns;t++){
                if(x>0){
                    if(city_grid[y][x-1]==1)continue;
                    clauses.push_back({-q(x-1,y,kk,t,1)});
                }
                if(x<N_cols-1){
                    if(city_grid[y][x+1]==1)continue;
                    clauses.push_back({-q(x+1,y,kk,t,3)});
                }
                if(y>0){
                    if(city_grid[y-1][x]==1)continue;
                    clauses.push_back({-q(x,y-1,kk,t,2)});
                }
                if(y<M_rows-1){
                    if(city_grid[y+1][x]==1)continue;
                    clauses.push_back({-q(x,y+1,kk,t,0)});
                }
            }
        }
    }

}


// for ensuring that only 1 arrow of k line is going inside end cell of k line
void endcellconditions(vector<MetroLine>&lines,vector<vector<int>>&clauses) {
    for(int k=0;k<K_lines;k++){
        int x=lines[k].end[0];
        int y=lines[k].end[1];
        vector<int>insidearrows;
        for(int t=0;t<=J_turns;t++){
            if(x>0){
                //if(city_grid[y][x-1]==1)continue;
                insidearrows.push_back(q(x-1,y,k,t,1));
            }
            if(x<N_cols-1){
                //if(city_grid[y][x+1]==1)continue;
                insidearrows.push_back(q(x+1,y,k,t,3));
            }
            if(y>0){
                //if(city_grid[y-1][x]==1)continue;
                insidearrows.push_back(q(x,y-1,k,t,2));
            }
            if(y<M_rows-1){
                //if(city_grid[y+1][x]==1)continue;
                insidearrows.push_back(q(x,y+1,k,t,0));
            }
        }
        sum_at_most_one(insidearrows,clauses);
        sum_at_least_one(insidearrows,clauses);

        for(int t=0;t<=J_turns;t++){
            if(x>0 && city_grid[y][x-1]!=1){
                clauses.push_back({-q(x-1,y,k,t,1), e(k,t)});
            }
            if(x<N_cols-1 && city_grid[y][x+1]!=1){
                clauses.push_back({-q(x+1,y,k,t,3), e(k,t)});
            }
            if(y>0 && city_grid[y-1][x]!=1){
                clauses.push_back({-q(x,y-1,k,t,2), e(k,t)});
            }
            if(y<M_rows-1 && city_grid[y+1][x]!=1){
                clauses.push_back({-q(x,y+1,k,t,0), e(k,t)});
            }
        }

        // ensuring that no other line arrow goes inside end cell of k line
        for(int kk=0;kk<K_lines;kk++){
            if(kk!=k){
                for(int t=0;t<=J_turns;t++){
                    if(x>0){
                        //if(city_grid[y][x-1]==1)continue;
                        clauses.push_back({-q(x-1,y,kk,t,1)});
                    }
                    if(x<N_cols-1){
                        //if(city_grid[y][x+1]==1)continue;
                        clauses.push_back({-q(x+1,y,kk,t,3)});
                    }
                    if(y>0){
                        //if(city_grid[y-1][x]==1)continue;
                        clauses.push_back({-q(x,y-1,kk,t,2)});
                    }
                    if(y<M_rows-1){
                        //if(city_grid[y+1][x]==1)continue;
                        clauses.push_back({-q(x,y+1,kk,t,0)});
                        //cout << kk << " moving to " << k << endl;
                    }
                }
            }
        }
    }
}

void cornercells(vector<MetroLine>&lines,vector<vector<int>>&clauses){
    // all cells on left boundary with left arrow should be 0
    for(int y=0;y<M_rows;y++){
        int x=0;
        if(city_grid[y][x]==1)continue;
        for(int k=0;k<K_lines;k++){
            for(int t=0;t<=J_turns;t++){
                clauses.push_back({-q(x,y,k,t,3)});
            }
        }
    }
    // all cells on right boundary with right arrow should be 0
    for(int y=0;y<M_rows;y++){
        int x=N_cols-1;
        if(city_grid[y][x]==1)continue;
        for(int k=0;k<K_lines;k++){
            for(int t=0;t<=J_turns;t++){    
                clauses.push_back({-q(x,y,k,t,1)});
            }
        }
    }

    // all cells on top boundary with up arrow should be 0

    for(int x=0;x<N_cols;x++){
        int y=0;
        if(city_grid[y][x]==1)continue;
        for(int k=0;k<K_lines;k++){
            for(int t=0;t<=J_turns;t++){    
                clauses.push_back({-q(x,y,k,t,0)});
            }
        }
    }

    // all cells on bottom boundary with down arrow should be 0

    for(int x=0;x<N_cols;x++){
        int y=M_rows-1;
        if(city_grid[y][x]==1)continue;
        for(int k=0;k<K_lines;k++){
            for(int t=0;t<=J_turns;t++){    
                clauses.push_back({-q(x,y,k,t,2)});
            }
        }
    }
    
}

void flowconditions(vector<MetroLine>&lines,vector<vector<int>>&clauses){
    
    for(int k=0;k<K_lines;k++){
        for(int t=0;t<=J_turns;t++){
            for(int x=0;x<N_cols;x++){
                for(int y=0;y<M_rows;y++){
                    
                    // Skip if current cell is end cell
                    if(city_grid[y][x] == 1) continue;
                    
                    // Check if this is start cell for line k
                    bool is_start = (x == lines[k].start[0] && y == lines[k].start[1]);
                    
                    // === OUTGOING FLOW CONSTRAINTS ===
                    
                    // RIGHT arrow: if q(x,y,k,t,1) then something at (x+1,y)
                    if(x < N_cols-1) {
                        if(city_grid[y][x+1] == 1) {
                            // Next cell is end cell - let endcellconditions handle this
                        } else {
                            // Normal outgoing flow
                            if(t < J_turns) {
                                clauses.push_back({-q(x,y,k,t,1), q(x+1,y,k,t,1), q(x+1,y,k,t+1,0), q(x+1,y,k,t+1,2)});
                            } else {
                                clauses.push_back({-q(x,y,k,t,1), q(x+1,y,k,t,1)});
                            }
                        }
                    }
                    
                    // LEFT arrow: if q(x,y,k,t,3) then something at (x-1,y)
                    if(x > 0) {
                        if(city_grid[y][x-1] == 1) {
                            // Next cell is end cell
                        } else {
                            if(t < J_turns) {
                                clauses.push_back({-q(x,y,k,t,3), q(x-1,y,k,t,3), q(x-1,y,k,t+1,0), q(x-1,y,k,t+1,2)});
                            } else {
                                clauses.push_back({-q(x,y,k,t,3), q(x-1,y,k,t,3)});
                            }
                        }
                    }
                    
                    // UP arrow: if q(x,y,k,t,0) then something at (x,y-1)
                    if(y > 0) {
                        if(city_grid[y-1][x] == 1) {
                            // Next cell is end cell
                        } else {
                            if(t < J_turns) {
                                clauses.push_back({-q(x,y,k,t,0), q(x,y-1,k,t,0), q(x,y-1,k,t+1,1), q(x,y-1,k,t+1,3)});
                            } else {
                                clauses.push_back({-q(x,y,k,t,0), q(x,y-1,k,t,0)});
                            }
                        }
                    }
                    
                    // DOWN arrow: if q(x,y,k,t,2) then something at (x,y+1)
                    if(y < M_rows-1) {
                        if(city_grid[y+1][x] == 1) {
                            // Next cell is end cell
                        } else {
                            if(t < J_turns) {
                                clauses.push_back({-q(x,y,k,t,2), q(x,y+1,k,t,2), q(x,y+1,k,t+1,1), q(x,y+1,k,t+1,3)});
                            } else {
                                clauses.push_back({-q(x,y,k,t,2), q(x,y+1,k,t,2)});
                            }
                        }
                    }
                    
                    // === INCOMING FLOW CONSTRAINTS ===
                    
                    if(!is_start) {  // Skip incoming constraints for start cells
                        
                        // If RIGHT arrow at (x,y), must have come from somewhere
                        {
                            vector<int> incoming_options;
                            
                            // Option 1: From LEFT - cell (x-1,y) has RIGHT arrow pointing here
                            if(x > 0 && city_grid[y][x-1] != 1) {
                                incoming_options.push_back(q(x-1,y,k,t,1));
                            }
                            
                            // Option 2: From ABOVE - cell (x,y-1) has DOWN arrow pointing here (turn)
                            if(y > 0 && city_grid[y-1][x] != 1 && t > 0) {
                                incoming_options.push_back(q(x,y-1,k,t-1,2));
                            }
                            
                            // Option 3: From BELOW - cell (x,y+1) has UP arrow pointing here (turn)
                            if(y < M_rows-1 && city_grid[y+1][x] != 1 && t > 0) {
                                incoming_options.push_back(q(x,y+1,k,t-1,0));
                            }
                            
                            if(!incoming_options.empty()) {
                                vector<int> clause = {-q(x,y,k,t,1)};
                                clause.insert(clause.end(), incoming_options.begin(), incoming_options.end());
                                clauses.push_back(clause);
                            }
                            else{
                                clauses.push_back({-q(x,y,k,t,1)});
                            }
                        }
                        
                        // If LEFT arrow at (x,y), must have come from somewhere
                        {
                            vector<int> incoming_options;
                            
                            // Option 1: From RIGHT - cell (x+1,y) has LEFT arrow pointing here
                            if(x < N_cols-1 && city_grid[y][x+1] != 1) {
                                incoming_options.push_back(q(x+1,y,k,t,3));
                            }
                            
                            // Option 2: From ABOVE - cell (x,y-1) has DOWN arrow pointing here (turn)
                            if(y > 0 && city_grid[y-1][x] != 1 && t > 0) {
                                incoming_options.push_back(q(x,y-1,k,t-1,2));
                            }
                            
                            // Option 3: From BELOW - cell (x,y+1) has UP arrow pointing here (turn)
                            if(y < M_rows-1 && city_grid[y+1][x] != 1 && t > 0) {
                                incoming_options.push_back(q(x,y+1,k,t-1,0));
                            }
                            
                            if(!incoming_options.empty()) {
                                vector<int> clause = {-q(x,y,k,t,3)};
                                clause.insert(clause.end(), incoming_options.begin(), incoming_options.end());
                                clauses.push_back(clause);
                            }
                            else{
                                clauses.push_back({-q(x,y,k,t,3)});
                            }
                        }
                        
                        // If UP arrow at (x,y), must have come from somewhere
                        {
                            vector<int> incoming_options;
                            
                            // Option 1: From BELOW - cell (x,y+1) has UP arrow pointing here
                            if(y < M_rows-1 && city_grid[y+1][x] != 1) {
                                incoming_options.push_back(q(x,y+1,k,t,0));
                            }
                            
                            // Option 2: From LEFT - cell (x-1,y) has RIGHT arrow pointing here (turn)
                            if(x > 0 && city_grid[y][x-1] != 1 && t > 0) {
                                incoming_options.push_back(q(x-1,y,k,t-1,1));
                            }
                            
                            // Option 3: From RIGHT - cell (x+1,y) has LEFT arrow pointing here (turn)
                            if(x < N_cols-1 && city_grid[y][x+1] != 1 && t > 0) {
                                incoming_options.push_back(q(x+1,y,k,t-1,3));
                            }
                            
                            if(!incoming_options.empty()) {
                                vector<int> clause = {-q(x,y,k,t,0)};
                                clause.insert(clause.end(), incoming_options.begin(), incoming_options.end());
                                clauses.push_back(clause);
                            }
                            else{
                                clauses.push_back({-q(x,y,k,t,0)});
                            }
                        }
                        
                        // If DOWN arrow at (x,y), must have come from somewhere
                        {
                            vector<int> incoming_options;
                            
                            // Option 1: From ABOVE - cell (x,y-1) has DOWN arrow pointing here
                            if(y > 0 && city_grid[y-1][x] != 1) {
                                incoming_options.push_back(q(x,y-1,k,t,2));
                            }
                            
                            // Option 2: From LEFT - cell (x-1,y) has RIGHT arrow pointing here (turn)
                            if(x > 0 && city_grid[y][x-1] != 1 && t > 0) {
                                incoming_options.push_back(q(x-1,y,k,t-1,1));
                            }
                            
                            // Option 3: From RIGHT - cell (x+1,y) has LEFT arrow pointing here (turn)
                            if(x < N_cols-1 && city_grid[y][x+1] != 1 && t > 0) {
                                incoming_options.push_back(q(x+1,y,k,t-1,3));
                            }
                            
                            if(!incoming_options.empty()) {
                                vector<int> clause = {-q(x,y,k,t,2)};
                                clause.insert(clause.end(), incoming_options.begin(), incoming_options.end());
                                clauses.push_back(clause);
                            }
                            else{
                                clauses.push_back({-q(x,y,k,t,2)});
                            }
                        }
                    }
                }
            }
        }
    }
}


int main(int argc,char* argv[]){
    if (argc!=2){
        std::cerr << "Usage: " << argv[0] << " <input_city_file>" << std::endl;
        return 1;
    }
    std::ifstream city_file(argv[1]);
    int scenario;
    city_file >> scenario >> N_cols >> M_rows >> K_lines >> J_turns;
    city_grid.resize(M_rows, vector<int>(N_cols, -1));
    std::vector<MetroLine> lines(K_lines);
    for (int k = 0; k < K_lines; ++k) {
        lines[k].start.resize(2);
        lines[k].end.resize(2);
        int sk0, sk1, ek0, ek1;
        city_file >> sk0 >> sk1 >> ek0 >> ek1;
        lines[k].start[0] = sk0;
        lines[k].start[1] = sk1;
        lines[k].end[0] = ek0;
        lines[k].end[1] = ek1;
        city_grid[sk1][sk0] = 0;
        city_grid[ek1][ek0] = 1;
    }
    std::vector<std::vector<int>> clauses;
    maxvar+= e(K_lines-1,J_turns+1)+1;
    // q_on_end_cells(lines,clauses);
    normalcelluniqueness(lines,clauses);
    endcelluniqueness(lines,clauses);
    startcellconditions(lines,clauses);
    // endcellconditions(lines,clauses);
    cornercells(lines,clauses);
    flowconditions(lines,clauses);

    std::cout << "p cnf " << maxvar << " " << clauses.size() << std::endl;
    for (const auto& clause : clauses) {
        for (int var : clause) {
            std::cout << var << " ";
        }
        std::cout << "0" << std::endl;
    }

    return 0;
}