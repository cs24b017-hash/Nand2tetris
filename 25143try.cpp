
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include<filesystem>
using namespace std;
namespace fs = std ::filesystem;
class VMTranslator {
    ofstream outputFile;
    string fileName;
    int labelCounter = 0;
    string currentFunctionName = "";

public:
    VMTranslator(const string& outputFileName) {
        outputFile.open(outputFileName);
    }

    ~VMTranslator() {
        if (outputFile.is_open()) outputFile.close();
    }

    void writeInit() {
        outputFile << "// Bootstrap code\n"
                   << "@256\nD=A\n@SP\nM=D\n";
        writeCall("Sys.init", 0);
    }

    void setFileName(const string& inputFileName) {
        fileName = inputFileName.substr(0, inputFileName.find_last_of('.'));
    }

    void translateFile(const string& inputFileName) {
        setFileName(inputFileName);
        ifstream inputFile(inputFileName);
        string line;
        while (getline(inputFile, line)) {
            size_t commentPos = line.find("//");
            if (commentPos != string::npos) line = line.substr(0, commentPos);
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
            } else if (cmd == "label") {
                ss >> arg1;
                writeLabel(arg1);
            } else if (cmd == "goto") {
                ss >> arg1;
                writeGoto(arg1);
            } else if (cmd == "if-goto") {
                ss >> arg1;
                writeIfGoto(arg1);
            } else if (cmd == "function") {
                ss >> arg1 >> arg2;
                currentFunctionName = arg1;
                writeFunction(arg1, arg2);
            } else if (cmd == "call") {
                ss >> arg1 >> arg2;
                writeCall(arg1, arg2);
            } else if (cmd == "return") {
                writeReturn();
            }
        }
        inputFile.close();
    }

private:
    // void writeInit() {
    //     outputFile << "// Bootstrap code\n"
    //                << "@256\nD=A\n@SP\nM=D\n";
    //     writeCall("Sys.init", 0);
    // }

    void trim(string& s) {
        size_t start = s.find_first_not_of(" \t\r\n");
        size_t end = s.find_last_not_of(" \t\r\n");
        s = (start == string::npos) ? "" : s.substr(start, end - start + 1);
    }

    bool isArithmetic(const string& cmd) {
        return cmd == "add" || cmd == "sub" || cmd == "neg" ||
               cmd == "eq" || cmd == "gt" || cmd == "lt" ||
               cmd == "and" || cmd == "or" || cmd == "not";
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

    void writeArithmetic(const string& cmd) {
        if (cmd == "add") {
            outputFile << "// add\n@SP\nAM=M-1\nD=M\nA=A-1\nM=M+D\n";
        } else if (cmd == "sub") {
            outputFile << "// sub\n@SP\nAM=M-1\nD=M\nA=A-1\nM=M-D\n";
        } else if (cmd == "neg") {
            outputFile << "// neg\n@SP\nA=M-1\nM=-M\n";
        } else if (cmd == "eq" || cmd == "gt" || cmd == "lt") {
            string jumpCmd = (cmd == "eq") ? "JEQ" : (cmd == "gt") ? "JGT" : "JLT";
            string labelTrue = "LABEL_TRUE_" + to_string(labelCounter);
            string labelEnd = "LABEL_END_" + to_string(labelCounter);
            labelCounter++;
            outputFile << "// " << cmd << "\n"
                       << "@SP\nAM=M-1\nD=M\nA=A-1\nD=M-D\n"
                       << "@" << labelTrue << "\nD;" << jumpCmd << "\n"
                       << "@SP\nA=M-1\nM=0\n"
                       << "@" << labelEnd << "\n0;JMP\n"
                       << "(" << labelTrue << ")\n"
                       << "@SP\nA=M-1\nM=-1\n"
                       << "(" << labelEnd << ")\n";
        } else if (cmd == "and") {
            outputFile << "// and\n@SP\nAM=M-1\nD=M\nA=A-1\nM=M&D\n";
        } else if (cmd == "or") {
            outputFile << "// or\n@SP\nAM=M-1\nD=M\nA=A-1\nM=M|D\n";
        } else if (cmd == "not") {
            outputFile << "// not\n@SP\nA=M-1\nM=!M\n";
        }
    }

    void writePushPop(const string& cmd, const string& segment, int index) {
        if (cmd == "push") {
            if (segment == "constant") {
                outputFile << "// push constant " << index << "\n"
                           << "@" << index << "\nD=A\n@SP\nA=M\nM=D\n@SP\nM=M+1\n";
            } else if (segment == "local" || segment == "argument" || segment == "this" || segment == "that") {
                string baseAddr = getSegmentPointer(segment);
                outputFile << "// push " << segment << " " << index << "\n"
                           << "@" << baseAddr << "\nD=M\n@" << index << "\nA=D+A\nD=M\n@SP\nA=M\nM=D\n@SP\nM=M+1\n";
            } else if (segment == "temp") {
                int addr = 5 + index;
                outputFile << "// push temp " << index << "\n"
                           << "@" << addr << "\nD=M\n@SP\nA=M\nM=D\n@SP\nM=M+1\n";
            } else if (segment == "pointer") {
                int addr = (index == 0) ? 3 : 4;
                outputFile << "// push pointer " << index << "\n"
                           << "@" << addr << "\nD=M\n@SP\nA=M\nM=D\n@SP\nM=M+1\n";
            } else if (segment == "static") {
                outputFile << "// push static " << index << "\n"
                           << "@" << fileName << "." << index << "\nD=M\n@SP\nA=M\nM=D\n@SP\nM=M+1\n";
            }
        } else if (cmd == "pop") {
            if (segment == "local" || segment == "argument" || segment == "this" || segment == "that") {
                string baseAddr = getSegmentPointer(segment);
                outputFile << "// pop " << segment << " " << index << "\n"
                           << "@" << baseAddr << "\nD=M\n@" << index << "\nD=D+A\n@R13\nM=D\n"
                           << "@SP\nAM=M-1\nD=M\n@R13\nA=M\nM=D\n";
            } else if (segment == "temp") {
                int addr = 5 + index;
                outputFile << "// pop temp " << index << "\n"
                           << "@SP\nAM=M-1\nD=M\n@" << addr << "\nM=D\n";
            } else if (segment == "pointer") {
                int addr = (index == 0) ? 3 : 4;
                outputFile << "// pop pointer " << index << "\n"
                           << "@SP\nAM=M-1\nD=M\n@" << addr << "\nM=D\n";
            } else if (segment == "static") {
                outputFile << "// pop static " << index << "\n"
                           << "@SP\nAM=M-1\nD=M\n@" << fileName << "." << index << "\nM=D\n";
            }
        }
    }

    void writeLabel(const string& label) {
        outputFile << "(" << currentFunctionName << "$" << label << ")\n";
    }

    void writeGoto(const string& label) {
        outputFile << "@" << currentFunctionName << "$" << label << "\n0;JMP\n";
    }

    void writeIfGoto(const string& label) {
        outputFile << "@SP\nAM=M-1\nD=M\n@" << currentFunctionName << "$" << label << "\nD;JNE\n";
    }

    void writeFunction(const string& functionName, int numLocals) {
        outputFile << "(" << functionName << ")\n";
        for (int i = 0; i < numLocals; ++i) {
            outputFile << "@0\n";
            outputFile << "D=A\n";
            outputFile << "@SP\n";
            outputFile << "A=M\n";
            outputFile << "M=D\n";
            outputFile << "@SP\nM=M+1\n";
        }
    }

    void writeCall(const string& functionName, int numArgs) {
        string return_Label = "RETURN_LABEL_" + to_string(labelCounter++);
        outputFile << "@" << return_Label << "\n";
        outputFile << "D=A\n";
        outputFile << "@SP\n";
        outputFile << "A=M\n";
        outputFile << "M=D\n";
        outputFile << "@SP\n";
        outputFile << "M=M+1\n";

        outputFile << "@LCL\n";
        outputFile << "D=M\n";
        outputFile << "@SP\n";
        outputFile << "A=M\n";
        outputFile << "M=D\n";
        outputFile << "@SP\n";
        outputFile << "M=M+1\n";
      
        outputFile << "@ARG\n";
        outputFile << "D=M\n";
        outputFile << "@SP\n";
        outputFile << "A=M\n";
        outputFile << "M=D\n";
        outputFile << "@SP\n";
        outputFile << "M=M+1\n";   

        outputFile << "@THIS\n";
        outputFile << "D=M\n";
        outputFile << "@SP\n";
        outputFile << "A=M\n";
        outputFile << "M=D\n";
        outputFile << "@SP\n";
        outputFile << "M=M+1\n";

        outputFile << "@THAT\n";
        outputFile << "D=M\n";
        outputFile << "@SP\n";
        outputFile << "A=M\n";
        outputFile <<  "M=D\n";
        outputFile << "@SP\n";
        outputFile << "M=M+1\n"; 
             
        outputFile << "@SP\n";
        outputFile << "D=M\n";
        outputFile << "@5\n";
        outputFile << "D=D-A\n";
        outputFile << "@" << numArgs << "\n";
        outputFile << "D=D-A\n";
        outputFile << "@ARG\n";
        outputFile << "M=D\n";

        outputFile << "@SP\n";
        outputFile << "D=M\n";
        outputFile << "@LCL\n";
        outputFile << "M=D\n";

        outputFile << "@" << functionName;
        outputFile << "\n";
        outputFile << "0;JMP\n";
        outputFile << "(" << return_Label << ")\n";
    }

    void writeReturn() {
        outputFile << "@LCL\n";
        outputFile << "D=M\n";
        outputFile << "@R13\n";
        outputFile << "M=D\n";

        outputFile << "@5\n";
        outputFile << "A=D-A\n";
        outputFile << "D=M\n";
        outputFile << "@R14\n";
        outputFile << "M=D\n";

        outputFile << "@SP\n";
        outputFile << "AM=M-1\n";
        outputFile << "D=M\n";
        outputFile << "@ARG\n";
        outputFile << "A=M\n";
        outputFile << "M=D\n";

        outputFile << "@ARG\n";
        outputFile << "D=M+1\n";
        outputFile << "@SP\n";
        outputFile << "M=D\n";

        outputFile << "@R13\n";
        outputFile << "AM=M-1\n";
        outputFile << "D=M\n";
        outputFile << "@THAT\n";
        outputFile << "M=D\n";

        outputFile << "@R13\n";
        outputFile << "AM=M-1\n";
        outputFile << "D=M\n";
        outputFile << "@THIS\n";
        outputFile << "M=D\n";

        outputFile << "@R13\n";
        outputFile << "AM=M-1\n";
        outputFile << "D=M\n";
        outputFile << "@ARG\n";
        outputFile << "M=D\n";

        outputFile << "@R13\n";
        outputFile << "AM=M-1\n";
        outputFile << "D=M\n";
        outputFile << "@LCL\n";
        outputFile << "M=D\n";

        outputFile << "@R14\n";
        outputFile << "A=M\n";
        outputFile << "0;JMP\n";
    }
};

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cerr << "Usage: VMTranslator <inputfile1.vm> [inputfile2.vm ...]\n";
        return 1;
    }
    string outputFileName = "FibonacciElement.asm";
    VMTranslator translator(outputFileName);
    translator.writeInit(); // Write bootstrap code once

    for (int i = 1; i < argc; ++i) {
        fs::path path(argv[i]);

        if (fs::is_directory(path)) {
            // For each .vm file in directory
            for (auto& entry : fs::directory_iterator(path)) {
                if (entry.path().extension() == ".vm") {
                    cout << "Translating file: " << entry.path() << endl;
                    translator.translateFile(entry.path().string());
                }
            }
        } else {
            // Single file
            translator.translateFile(path.string());
        }
    }
    cout << "Translation completed.\n";
    return 0;
}
