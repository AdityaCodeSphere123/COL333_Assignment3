#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <set>
#include <utility>
#include <map>
#include <sstream>

using namespace std;

class MetroChecker {
private:
    // Input parameters
    int scenario, N, M, K, J, P;
    vector<pair<int, int>> starts, ends, hotspots;
    
    // Solution paths for each line
    vector<vector<pair<int, int>>> paths;
    
    // Grid occupation tracker
    vector<vector<int>> grid;  // -1 for empty, line number for occupied
    
    // Check if a point is within grid bounds
    bool isInBounds(int x, int y) const {
        return x >= 0 && x < N && y >= 0 && y < M;
    }
    
    // Check if two points are adjacent
    bool isAdjacent(const pair<int, int>& p1, const pair<int, int>& p2) const {
        int dx = abs(p1.first - p2.first);
        int dy = abs(p1.second - p2.second);
        return (dx == 1 && dy == 0) || (dx == 0 && dy == 1);
    }
    
    // Count turns in a path
    int countTurns(const vector<pair<int, int>>& path) const {
        if (path.size() < 3) return 0;
        
        int turns = 0;
        for (size_t i = 1; i < path.size() - 1; i++) {
            int dx1 = path[i].first - path[i-1].first;
            int dy1 = path[i].second - path[i-1].second;
            int dx2 = path[i+1].first - path[i].first;
            int dy2 = path[i+1].second - path[i].second;
            
            if (dx1 != dx2 || dy1 != dy2) {
                turns++;
            }
        }
        return turns;
    }

public:
    bool readCityFile(const string& filename) {
        ifstream fin(filename);
        if (!fin) {
            cerr << "Error: Cannot open " << filename << endl;
            return false;
        }
        
        fin >> scenario;
        if (scenario == 1) {
            fin >> N >> M >> K >> J;
            P = 0;
        } else {
            fin >> N >> M >> K >> J >> P;
        }
        
        starts.resize(K);
        ends.resize(K);
        for (int k = 0; k < K; k++) {
            int sx, sy, ex, ey;
            fin >> sx >> sy >> ex >> ey;
            starts[k] = {sx, sy};
            ends[k] = {sx, sy};
        }
        
        if (scenario == 2) {
            hotspots.resize(P);
            for (int i = 0; i < P; i++) {
                int px, py;
                fin >> px >> py;
                hotspots[i] = {px, py};
            }
        }
        
        // Initialize grid
        grid.resize(N, vector<int>(M, -1));
        return true;
    }
    
    bool readMetromapFile(const string& filename) {
        ifstream fin(filename);
        if (!fin) {
            cerr << "Error: Cannot open " << filename << endl;
            return false;
        }
        
        paths.resize(K);
        string line;
        int lineNum = 0;
        
        while (getline(fin, line)) {
            if (lineNum >= K) {
                cerr << "Error: Too many lines in metromap" << endl;
                return false;
            }
            
            istringstream iss(line);
            int x, y;
            vector<pair<int, int>>& path = paths[lineNum];
            
            while (iss >> x >> y) {
                path.push_back({x, y});
            }
            
            lineNum++;
        }
        
        return true;
    }
    
    bool checkSolution() const {
        // Check each line
        for (int k = 0; k < K; k++) {
            const auto& path = paths[k];
            
            // Check if path is empty
            if (path.empty()) {
                cerr << "Error: Line " << k << " has no path" << endl;
                return false;
            }
            
            // Check start and end points
            if (path.front() != starts[k]) {
                cerr << "Error: Line " << k << " doesn't start at correct point" << endl;
                return false;
            }
            if (path.back() != ends[k]) {
                cerr << "Error: Line " << k << " doesn't end at correct point" << endl;
                return false;
            }
            
            // Check continuity and bounds
            for (size_t i = 0; i < path.size(); i++) {
                const auto& point = path[i];
                
                // Check bounds
                if (!isInBounds(point.first, point.second)) {
                    cerr << "Error: Line " << k << " goes out of bounds at point (" 
                         << point.first << "," << point.second << ")" << endl;
                    return false;
                }
                
                // Check continuity with next point
                if (i < path.size() - 1) {
                    if (!isAdjacent(point, path[i+1])) {
                        cerr << "Error: Line " << k << " is not continuous between points ("
                             << point.first << "," << point.second << ") and ("
                             << path[i+1].first << "," << path[i+1].second << ")" << endl;
                        return false;
                    }
                }
                
                // Check collision with other lines
                if (grid[point.first][point.second] != -1 && 
                    grid[point.first][point.second] != k) {
                    cerr << "Error: Line " << k << " collides with line " 
                         << grid[point.first][point.second] << " at ("
                         << point.first << "," << point.second << ")" << endl;
                    return false;
                }
            }
            
            // Check number of turns
            int turns = countTurns(path);
            if (turns > J) {
                cerr << "Error: Line " << k << " has " << turns 
                     << " turns, exceeding limit of " << J << endl;
                return false;
            }
        }
        
        // For scenario 2, check if all hotspots are covered
        if (scenario == 2) {
            set<pair<int, int>> coveredPoints;
            for (const auto& path : paths) {
                for (const auto& point : path) {
                    coveredPoints.insert(point);
                }
            }
            
            for (const auto& hotspot : hotspots) {
                if (coveredPoints.find(hotspot) == coveredPoints.end()) {
                    cerr << "Error: Hotspot (" << hotspot.first << "," 
                         << hotspot.second << ") is not covered" << endl;
                    return false;
                }
            }
        }
        
        return true;
    }
};

int main(int argc, char** argv) {
    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " <input_prefix>" << endl;
        return 1;
    }
    
    string prefix = argv[1];
    string cityFile = prefix + ".city";
    string metromapFile = prefix + ".metromap";
    
    MetroChecker checker;
    
    if (!checker.readCityFile(cityFile)) {
        return 1;
    }
    
    if (!checker.readMetromapFile(metromapFile)) {
        return 1;
    }
    
    if (checker.checkSolution()) {
        cout << "Solution is VALID" << endl;
        return 0;
    } else {
        cout << "Solution is INVALID" << endl;
        return 1;
    }
}