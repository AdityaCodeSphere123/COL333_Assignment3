#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <algorithm>
#include <memory>
#include <set>
#include <map>

using namespace std;

//Variables
int N,M,K,J,P,scenario;

ofstream output;   
int var_size;
int clause_size;

vector <pair<int,int>> start_cells;
vector <pair<int,int>> end_cells;
vector <pair<int,int>> popular_cells;
vector<vector<bool>> start_cells;
vector<vector<bool>> end_cells;    
vector<pair<int,int>> directions {{1,0},{-1,0},{0,1},{0,-1}};
    
//Functions

//To check within bounds
bool is_valid (int x,int y){
    return (x>=0 && x>=0 && x<N && y<M);
}

//Path var mapping
int path_variable (int x,int y,int k,int t,int d){
    return 1 + (k * M * N * 4 * (J + 2)) + (x * M * 4 * (J + 2)) + (y * 4 * (J + 2)) + (d * (J + 2)) + t;
}

//End var mapping
int end_variable (int k,int t){

    int offset = k * M * N * 4 * (J + 2);
    return 1 + offset + (k * (J + 2)) + t;
}

//Atleast one
void Atleast_one (const vector<int>& vars) {

    if (vars.empty()) return;

    for (int lit : vars) {
            output << lit << " ";
    }

    output << "0\n";
    ++clauseCounter;
}

//Atmost one
void Atleast_one(const std::vector<int>& vars) {

    for (int i=0;i<vars.size();i++){
        for (int j=i+1;j<vars.size();j++){
            output << -vars[0] << " " << -vars[1] << " 0\n";
            ++clauseCounter;
        }
    }    
}

//Exactly one
void Exactly_one(const std::vector<int>& vars){
    Atleast_one (vars);
    Atleast_one(vars);
}

void generateSAT(){

    //=============================================================================
    //Constraint 1: Atmost one metro line in each non end cell
    for (int x = 0; x < N; ++x) {
        for ( int y = 0; y < M; ++y) {

                if (end_cells[y][x]==true){
                    vector<int> cellVars;
                    for (int k = 0; k < K; ++k) {
                        for (int d = 0; d < 4; ++d) {
                            for (int t = 0; t <= J; ++t) {
                                cellVars.push_back(path_variable(x, y, k, d, t));
                            }
                        }
                    }
                    addAtMostOne(cellVars);
                }
        }
    }
    //=============================================================================
    //Constraint 2
    //Constraint 3
    //Constraint 4
    //Constraint 5
    //Constraint 6
    //Constraint 7
    
}

int main( int argc, char* argv[]) {

    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <input_file_prefix>" << std::endl;
        return 1;
    }
    
    std::string prefix(argv[1]);
    std::string inputFile = prefix + ".city";
    std::string outputFile = prefix + ".satinput";
    
    clause_size=var_size=0;

    // Read input from file
    ifstream input(filename);

    if (!input.is_open()){
        cerr << "Error: Could not read input file " << inputFile << std::endl;
        return 1;
    }
        
    if (scenario==1){
        infile >> N >> M >> K >> J;
    }else{
        infile >> N >> M >> K >> J >> P;
    }

    start_cells.assign(M,vector<bool> (N,false));
    end_cells.assign(M,vector<bool> (N,false));

    for (int i = 0; i < K; ++i) {
        int sx, sy, ex, ey;
        infile >> sy >> sx >> ey >> ex;
        start_cells.push_back({sx, sy});
        end_cells.push_back({ex, ey});
        start_cells[sx][sy]=true;
        end_cells[ex][ey]=true;
    }

    if (scenario == 2) {
        for (int i = 0; i < P; ++i) {
            int px, py;
            infile >> py >> px;
            popular_cells.push_back({px, py});
        }
    }

    
         
    input.close();
    output.open(outputFile);
        
    // Reserve top line
    output << std::string(60, ' ') << "\n";
        
    // Write clauses
    generateSAT();
    output.close();

    // Write top line
    fstream update(outputFile, std::ios::in | std::ios::out);
    update.seekp(0, std::ios::beg);
    update << "p cnf " << variableCounter << " " << clauseCounter;
    update.close();
        
    return 0;
}
