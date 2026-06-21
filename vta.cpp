#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <unordered_map>

using namespace std;

class VMTranslator {
    ofstream outputFile;
    string fileName;
    int labelCounter = 0;

public:
    VMTranslator(const string& inputFileName) {
        fileName = inputFileName.substr(0, inputFileName.find_last_of('.'));
        outputFile.open(fileName + ".asm");
        if (!outputFile.is_open()) {
            cerr << "Failed to open output file.\n";
            exit(1);
        }
    }

    ~VMTranslator() {
        if (outputFile.is_open()) {
            outputFile.close();
        }
    }

    void translateFile(const string& inputFileName) {
        ifstream inputFile(inputFileName);
        if (!inputFile.is_open()) {
            cerr << "Failed to open input file.\n";
            exit(1);
        }

        string line;
        while (getline(inputFile, line)) {
            size_t commentPos = line.find("//");
            if (commentPos != string::npos)
                line = line.substr(0, commentPos);
            trim(line);
            if (line.empty()) continue;

            stringstream ss(line);
            string cmd, arg1;
            int arg2;
            ss >> cmd;

            if (isArithmetic(cmd)) {
                writeArithmetic(cmd);
            } else if (cmd == "push" || cmd == "pop") {
                ss >> arg1 >> arg2;
                writePushPop(cmd, arg1, arg2);
            }
        }

        inputFile.close();
    }

private:
    void trim(string& s) {
        size_t start = s.find_first_not_of(" \t\r\n");
        size_t end = s.find_last_not_of(" \t\r\n");
        if (start == string::npos) {
            s = "";
        } 
        else {
            s = s.substr(start, end - start + 1);
        }
    }

    bool isArithmetic(const string& cmd) {
        return cmd == "add" || cmd == "sub" || cmd == "neg" ||
               cmd == "eq" || cmd == "gt" || cmd == "lt" ||
               cmd == "and" || cmd == "or" || cmd == "not";
    }

    void writeArithmetic(const string& cmd) {
        if (cmd == "add") {
            outputFile << "// add\n"
                       << "@SP\nAM=M-1\nD=M\nA=A-1\nM=M+D\n";
        } else if (cmd == "sub") {
            outputFile << "// sub\n"
                       << "@SP\nAM=M-1\nD=M\nA=A-1\nM=M-D\n";
        } else if (cmd == "neg") {
            outputFile << "// neg\n"
                       << "@SP\nA=M-1\nM=-M\n";
        } else if (cmd == "eq" || cmd == "gt" || cmd == "lt") {
            string jumpCmd = (cmd == "eq") ? "JEQ" : (cmd == "gt") ? "JGT" : "JLT";
            string labelTrue = "LABEL_TRUE_" + to_string(labelCounter);
            string labelEnd = "LABEL_END_" + to_string(labelCounter);
            labelCounter++;

            outputFile << "// " << cmd << "\n"
                       << "@SP\nAM=M-1\nD=M\nA=A-1\nD=M-D\n"
                       << "@" << labelTrue << "\n"
                       << "D;" << jumpCmd << "\n"
                       << "@SP\nA=M-1\nM=0\n"   
                       << "@" << labelEnd << "\n"
                       << "0;JMP\n"
                       << "(" << labelTrue << ")\n"
                       << "@SP\nA=M-1\nM=-1\n"  
                       << "(" << labelEnd << ")\n";
        } else if (cmd == "and") {
            outputFile << "// and\n"
                       << "@SP\nAM=M-1\nD=M\nA=A-1\nM=M&D\n";
        } else if (cmd == "or") {
            outputFile << "// or\n"
                       << "@SP\nAM=M-1\nD=M\nA=A-1\nM=M|D\n";
        } else if (cmd == "not") {
            outputFile << "// not\n"
                       << "@SP\nA=M-1\nM=!M\n";
        }
    }

    void writePushPop(const string& cmd, const string& segment, int index) {
        if (cmd == "push") {
            if (segment == "constant") {
                outputFile << "// push constant " << index << "\n"
                           << "@" << index << "\n"
                           << "D=A\n"
                           << "@SP\nA=M\nM=D\n"
                           << "@SP\nM=M+1\n";
            } else if (segment == "local" || segment == "argument" || segment == "this" || segment == "that") {
                string baseAddr = getSegmentPointer(segment);
                outputFile << "// push " << segment << " " << index << "\n"
                           << "@" << baseAddr << "\n"
                           << "D=M\n"
                           << "@" << index << "\n"
                           << "A=D+A\n"
                           << "D=M\n"
                           << "@SP\nA=M\nM=D\n"
                           << "@SP\nM=M+1\n";
            } else if (segment == "temp") {
                int addr = 5 + index;
                outputFile << "// push temp " << index << "\n"
                           << "@" << addr << "\n"
                           << "D=M\n"
                           << "@SP\nA=M\nM=D\n"
                           << "@SP\nM=M+1\n";
            } else if (segment == "pointer") {
                int addr = (index == 0) ? 3 : 4;
                outputFile << "// push pointer " << index << "\n"
                           << "@" << addr << "\n"
                           << "D=M\n"
                           << "@SP\nA=M\nM=D\n"
                           << "@SP\nM=M+1\n";
            } else if (segment == "static") {
                outputFile << "// push static " << index << "\n"
                           << "@" << fileName << "." << index << "\n"
                           << "D=M\n"
                           << "@SP\nA=M\nM=D\n"
                           << "@SP\nM=M+1\n";
            }
        } else if (cmd == "pop") {
            if (segment == "local" || segment == "argument" || segment == "this" || segment == "that") {
                string baseAddr = getSegmentPointer(segment);
                outputFile << "// pop " << segment << " " << index << "\n"
                           << "@" << baseAddr << "\n"
                           << "D=M\n"
                           << "@" << index << "\n"
                           << "D=D+A\n"
                           << "@R13\nM=D\n"      
                           << "@SP\nAM=M-1\nD=M\n"
                           << "@R13\nA=M\nM=D\n";
            } else if (segment == "temp") {
                int addr = 5 + index;
                outputFile << "// pop temp " << index << "\n"
                           << "@SP\nAM=M-1\nD=M\n"
                           << "@" << addr << "\n"
                           << "M=D\n";
            } else if (segment == "pointer") {
                int addr = (index == 0) ? 3 : 4;
                outputFile << "// pop pointer " << index << "\n"
                           << "@SP\nAM=M-1\nD=M\n"
                           << "@" << addr << "\n"
                           << "M=D\n";
            } else if (segment == "static") {
                outputFile << "// pop static " << index << "\n"
                           << "@SP\nAM=M-1\nD=M\n"
                           << "@" << fileName << "." << index << "\n"
                           << "M=D\n";
            }
        }
    }

    string getSegmentPointer(const string& segment) {
        static unordered_map<string, string> segmentMap = {
            {"local", "LCL"},
            {"argument", "ARG"},
            {"this", "THIS"},
            {"that", "THAT"}
        };
        return segmentMap[segment];
    }
};
int main(int argc, char* argv[]) {
    if (argc != 2) {
        cerr << "Usage: VMTranslator <inputfile.vm>\n";
        return 1;
    }

    string inputFile = argv[1];
    VMTranslator translator(inputFile);
    translator.translateFile(inputFile);

    cout << "Translation completed.\n";
    return 0;
}
