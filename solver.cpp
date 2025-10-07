#include <iostream>
#include <fstream>
#include <string>
#include <cstdlib>
#include <cstdio>

using namespace std;

int main(int argc, char* argv[]) {
    if (argc != 2) {
        cerr << "Usage: ./solver <testcase>" << endl;
        cerr << "Example: ./solver test_simple" << endl;
        return 1;
    }

    string testcase = argv[1];
    string city_file = testcase + ".city";
    string satinput_file = testcase + ".satinput";
    string satoutput_file = testcase + ".satoutput";
    string metromap_file = testcase + ".metromap";

    cout << "=== Metro Map SAT Solver ===" << endl;
    cout << "Processing testcase: " << testcase << endl;

    // Step 1: Check if input city file exists
    ifstream city_check(city_file);
    if (!city_check.is_open()) {
        cerr << "Error: City file '" << city_file << "' not found!" << endl;
        return 1;
    }
    city_check.close();
    cout << "✓ Found city file: " << city_file << endl;

    // Step 2: Run the encoder
    cout << "\n[Step 1/3] Running encoder..." << endl;
    string encoder_cmd = "./encoder " + testcase;
    int encoder_result = system(encoder_cmd.c_str());
    
    if (encoder_result != 0) {
        cerr << "Error: Encoder failed with exit code " << encoder_result << endl;
        return 1;
    }

    // Check if satinput file was generated
    ifstream satinput_check(satinput_file);
    if (!satinput_check.is_open()) {
        cerr << "Error: Encoder did not generate SAT input file!" << endl;
        return 1;
    }
    satinput_check.close();
    cout << "✓ Generated SAT input: " << satinput_file << endl;

    // Step 3: Run MiniSat solver
    cout << "\n[Step 2/3] Running MiniSat solver..." << endl;
    
    // Check if minisat is available
    int minisat_check = system("which minisat > /dev/null 2>&1");
    if (minisat_check != 0) {
        cerr << "Error: MiniSat solver not found!" << endl;
        cerr << "Please install MiniSat or ensure it's in your PATH." << endl;
        cerr << "On macOS: brew install minisat" << endl;
        cerr << "On Ubuntu: sudo apt-get install minisat" << endl;
        return 1;
    }

    string minisat_cmd = "minisat " + satinput_file + " " + satoutput_file + " > /dev/null 2>&1";
    int minisat_result = system(minisat_cmd.c_str());
    
    if (minisat_result != 0) {
        cerr << "Error: MiniSat failed. The problem might be unsatisfiable." << endl;
        
        // Check if the problem is unsatisfiable
        ifstream sat_check(satoutput_file);
        string first_line;
        if (sat_check.is_open() && getline(sat_check, first_line)) {
            if (first_line == "UNSAT") {
                cerr << "The SAT problem is UNSATISFIABLE - no solution exists for this metro map configuration." << endl;
            }
            sat_check.close();
        }
        return 1;
    }

    // Check if satoutput file was generated and is satisfiable
    ifstream satoutput_check(satoutput_file);
    if (!satoutput_check.is_open()) {
        cerr << "Error: MiniSat did not generate output file!" << endl;
        return 1;
    }
    
    string sat_result;
    getline(satoutput_check, sat_result);
    satoutput_check.close();
    
    if (sat_result == "UNSAT") {
        cout << "✗ Problem is UNSATISFIABLE - no valid metro map exists!" << endl;
        return 1;
    } else if (sat_result == "SAT") {
        cout << "✓ Problem is SATISFIABLE - solution found!" << endl;
    } else {
        cerr << "Error: Unexpected MiniSat output format!" << endl;
        return 1;
    }

    // Step 4: Run the decoder
    cout << "\n[Step 3/3] Running decoder..." << endl;
    string decoder_cmd = "./decoder " + testcase;
    int decoder_result = system(decoder_cmd.c_str());
    
    if (decoder_result != 0) {
        cerr << "Error: Decoder failed with exit code " << decoder_result << endl;
        return 1;
    }

    // Check if metromap file was generated
    ifstream metromap_check(metromap_file);
    if (!metromap_check.is_open()) {
        cerr << "Error: Decoder did not generate metro map file!" << endl;
        return 1;
    }
    metromap_check.close();
    cout << "✓ Generated metro map: " << metromap_file << endl;

    cout << "\n=== SUCCESS ===" << endl;
    cout << "Metro map solution generated successfully!" << endl;
    cout << "Output file: " << metromap_file << endl;

    // Display the solution
    cout << "\n=== SOLUTION ===" << endl;
    ifstream solution_file(metromap_file);
    string line;
    int line_num = 1;
    while (getline(solution_file, line)) {
        cout << "Metro Line " << line_num << ": " << line << endl;
        line_num++;
    }
    solution_file.close();

    return 0;
}