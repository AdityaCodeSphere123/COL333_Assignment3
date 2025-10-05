#include <iostream>
#include <fstream>
#include <vector>

using namespace std;

//Global Variables
int N,M,K,J,P,scenario;
int TOTAL_VARS;

vector <pair<int,int>> start_cells;
vector <pair<int,int>> end_cells;
vector <pair<int,int>> popular_cells;
vector<vector<int>> clauses;

//Generating 
void generate_constraints(){

    //Constraint 1: At most one metro line in each cell
    TOTAL_VARS+=N*M*K;

    for (int r=0;r<M;r++){
        for (int c=0;c<N;c++){
            for (int k1=0;k1<K;k1++){
                for (int k2=k1+1;k2<K;k2++){
                    
                    int Ak1 = 1 + k1*N*M + r*N + c;
                    int Ak2 = 1 + k2*N*M + r*N + c;

                    vector<int> clause = {-1*Ak1,-1*Ak2};
                    clauses.push_back(clause);
                }
            }
        }
    }

    //Constrains 2,3 To be implemented using nipun's idea.

    //Constarint 4: Popular cells must be filled (ONLY FOR SCENARIO 2)
    if (scenario==2){
        for (auto p:popular_cells){
            vector <int> clause;

            int r=p.first;
            int c=p.second;

            for (int k=0;k<K;k++){

                int Ak =1 + k*N*M + r*N + c;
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
        infile >> sx >> sy >> ex >> ey;
        start_cells.push_back({sx, sy});
        end_cells.push_back({ex, ey});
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
