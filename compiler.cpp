#include <bits/stdc++.h>
#include <filesystem>
using namespace std;
namespace fs = std::filesystem;

const set<string> keywords = {
    "class", "constructor", "function", "method", "field", "static", "var",
    "int", "char", "boolean", "void", "true", "false", "null", "this", "let",
    "do", "if", "else", "while", "return"
};
const set<char> symbols = {'{','}','(',')','[',']','.',',',';','+','-','*','/','&','|','<','>','=','~'};

struct Token { 
    string type, value; 
};

vector<Token> tokenize(const string& input){
    vector<Token> tokens;
    int i = 0; int n = (int)input.size();
    while (i < n){
        if (isspace((unsigned char)input[i])){ 
            i++; 
            continue; 
        }

        if (input[i] == '/'){
            if (i+1 < n && input[i+1] == '/'){
                while (i < n && input[i] != '\n') i++;
                continue;
            }
            if (i+1 < n && input[i+1] == '*'){
                i += 2;
                while (i+1 < n && !(input[i] == '*' && input[i+1] == '/')) i++;
                if (i+1 < n) i += 2;
                continue;
            }
        }

        if (symbols.count(input[i])){
            tokens.push_back({"symbol", string(1, input[i])});
            i++; 
            continue;
        }
        if (isdigit((unsigned char)input[i])){
            int start = i; 
            while (i < n && isdigit((unsigned char)input[i])) {
                i++;
            }
            tokens.push_back({"integerConstant", input.substr(start, i-start)});
            continue;
        }
        if (input[i] == '"'){
            i++; 
            int start = i; 
            while (i < n && input[i] != '"') i++; 
            tokens.push_back({"stringConstant", input.substr(start, i-start)});
            if (i < n) i++;
            continue;
        }
        if (isalpha((unsigned char)input[i]) || input[i] == '_'){
            int start = i;
            while ((i < n) && (isalnum((unsigned char)input[i]) || input[i] == '_')) {
                i++;
            }
            string v = input.substr(start, i-start);
            if (keywords.count(v)) tokens.push_back({"keyword", v});
            else tokens.push_back({"identifier", v});
            continue;
        }
        i++; 
    }
    return tokens;
}

string makeOutputFileName(const string& inputFile){
    int dot = (int)inputFile.find_last_of('.');
    if (dot == (int)string::npos) return inputFile + ".vm";
    return inputFile.substr(0, dot) + ".vm";
}

string makeOutputFileName(const fs::path& p){
    if (!p.has_extension()) return (p.string() + ".vm");
    fs::path out = p;
    out.replace_extension(".vm");
    return out.string();
}

class SymbolTable{
    struct Sym{ string type; string kind; int index; };
    unordered_map<string, Sym> classScope;
    unordered_map<string, Sym> subScope;
    int counts[4] = {0,0,0,0};
public:
    void startSubroutine(){ 
        subScope.clear(); 
        counts[2] = counts[3] = 0;
    }
    void define(const string& name, const string& type, const string& kind){
        int idx = 0;
        if (kind == "static"){
            idx = counts[0]++; 
            classScope[name] = {type, kind, idx}; 
        }
        else if (kind == "field"){ 
            idx = counts[1]++; 
            classScope[name] = {type, kind, idx}; 
        }
        else if (kind == "arg"){ 
            idx = counts[2]++; 
            subScope[name] = {type, kind, idx}; 
        }
        else if (kind == "var"){ 
            idx = counts[3]++; 
            subScope[name] = {type, kind, idx}; 
        }
    }
    int varCount(const string& kind){ 
        if (kind=="static") return counts[0]; 
        if (kind=="field") return counts[1]; 
        if (kind=="arg") return counts[2]; 
        if (kind=="var") return counts[3]; 
        return 0; 
    }
    string kindOf(const string& name){ 
        if (subScope.count(name)) return subScope[name].kind; 
        if (classScope.count(name)) return classScope[name].kind; 
        return ""; 
    }
    string typeOf(const string& name){ 
        if (subScope.count(name)) return subScope[name].type; 
        if (classScope.count(name)) return classScope[name].type; 
        return ""; 
    }
    int indexOf(const string& name){ 
        if (subScope.count(name)) return subScope[name].index; 
        if (classScope.count(name)) return classScope[name].index; 
        return -1; 
    }
};

class VMWriter{
    ofstream& out;
public:
    VMWriter(ofstream& o): out(o){}
    void writePush(const string& segment, int index){ 
        out << "push " << segment << " " << index << "\n"; 
    }
    void writePop(const string& segment, int index){ 
        out << "pop " << segment << " " << index << "\n"; 
    }
    void writeArithmetic(const string& cmd){ 
        out << cmd << "\n"; 
    }
    void writeLabel(const string& l){ 
        out << "label " << l << "\n"; 
    }
    void writeGoto(const string& l){ 
        out << "goto " << l << "\n"; 
    }
    void writeIf(const string& l){ 
        out << "if-goto " << l << "\n"; 
    }
    void writeCall(const string& name, int nArgs){ 
        out << "call " << name << " " << nArgs << "\n"; 
    }
    void writeFunction(const string& name, int nLocals){ 
        out << "function " << name << " " << nLocals << "\n"; 
    }
    void writeReturn(){ 
        out << "return\n"; 
    }
};

class CompilationEngine{
    vector<Token>& tokens; 
    int idx = 0;
    VMWriter& vm; 
    SymbolTable& st; 
    string className; 
    int labelCount = 0;
public:
    CompilationEngine(vector<Token>& t, VMWriter& v, SymbolTable& s): tokens(t), vm(v), st(s){}
    Token curr(){ 
        return tokens[idx]; 
    }
    bool hasMore(){ 
        return idx < (int)tokens.size(); 
    }
    void advance(){ 
        if(idx < (int)tokens.size()-1) idx++; 
    }
    bool peekIs(const string& type, const string& val=""){ 
        if (!hasMore()) return false; 
        if (tokens[idx].type != type) return false; 
        if (!val.empty() && tokens[idx].value != val) return false; 
        return true; 
    }
    void expect(const string& type, const string& val=""){
        if (!hasMore() || tokens[idx].type != type || (!val.empty() && tokens[idx].value != val)){
            cerr << "Parse error: expected " << type << " " << val << ", got " << (hasMore()? tokens[idx].type+" "+tokens[idx].value : string("<eof>")) << endl; 
            exit(1);
        }
    }
    void process(const string& type, const string& val=""){ 
        expect(type,val); 
        advance(); 
    }

    void compile(){ 
        compileClass(); 
    }

    void compileClass(){
        process("keyword","class"); 
        className = tokens[idx].value; 
        process("identifier"); 
        process("symbol","{");
        while (peekIs("keyword") && (tokens[idx].value=="static" || tokens[idx].value=="field")) {
            compileClassVarDec();
        }
        while (peekIs("keyword") && (tokens[idx].value=="constructor" || tokens[idx].value=="function" || tokens[idx].value=="method")){ 
            compileSubroutine();
        }
        process("symbol","}");
    }

    void compileClassVarDec(){
        string kind = tokens[idx].value; 
        process("keyword"); 
        string type = tokens[idx].value; 
        if (peekIs("keyword") || peekIs("identifier")) { 
            type = tokens[idx].value; advance(); 
        } 
        else { 
            cerr<<"Expected type"<<endl; 
            exit(1); 
        }
        string name = tokens[idx].value; 
        process("identifier"); 
        st.define(name, type, kind);
        while (peekIs("symbol",",")){ 
            process("symbol",","); 
            name = tokens[idx].value; 
            process("identifier"); 
            st.define(name,type,kind); 
        }
        process("symbol",";");
    }

    void compileSubroutine(){
        string subType = tokens[idx].value; 
        process("keyword"); 
        if (peekIs("keyword") || peekIs("identifier")) advance(); 
        else { cerr<<"Expected return type"<<endl; exit(1); }
        string subName = tokens[idx].value; 
        process("identifier"); 
        process("symbol","(");
        st.startSubroutine();
        if (subType == "method"){
            st.define("this", className, "arg");
        }
        compileParameterList(); 
        process("symbol",")");
        process("symbol","{");
        while (peekIs("keyword","var")) {
            compileVarDec();
        }
        int nLocals = st.varCount("var");
        string fullName = className + "." + subName;
        vm.writeFunction(fullName, nLocals);
        if (subType == "constructor"){
            int nFields = st.varCount("field");
            vm.writePush("constant", nFields);
            vm.writeCall("Memory.alloc", 1);
            vm.writePop("pointer", 0);
        } else if (subType == "method"){
            vm.writePush("argument", 0);
            vm.writePop("pointer", 0);
        }
        compileStatements();
        process("symbol","}");
    }

    void compileParameterList(){
        if (peekIs("symbol",")")) return;
        while (!(peekIs("symbol",")"))){
            string type = tokens[idx].value; 
            if (peekIs("keyword")||peekIs("identifier")){ 
                type = tokens[idx].value; 
                advance(); 
            } 
            else { 
                cerr<<"Expected type in parameter"<<endl; exit(1); 
            }
            string name = tokens[idx].value; 
            process("identifier"); 
            st.define(name,type,"arg");
            if (peekIs("symbol",".")) break; 
            if (peekIs("symbol",",")) { 
                process("symbol",","); 
                continue; 
            }
            if (peekIs("symbol",")")) break;
        }
    }

    void compileVarDec(){
        process("keyword","var"); 
        string type = tokens[idx].value; 
        if (peekIs("keyword")||peekIs("identifier")){ 
            type = tokens[idx].value; 
            advance(); 
        } 
        else { 
            cerr<<"Expected type in varDec"<<endl; 
            exit(1); 
        }
        string name = tokens[idx].value; 
        process("identifier"); 
        st.define(name,type,"var");
        while (peekIs("symbol",",")){ 
            process("symbol",","); 
            name = tokens[idx].value; 
            process("identifier"); 
            st.define(name,type,"var"); 
        }
        process("symbol",";");
    }

    void compileStatements(){
        while (peekIs("keyword")){
            string kw = tokens[idx].value;
            if (kw == "let") compileLet();
            else if (kw == "if") compileIf();
            else if (kw == "while") compileWhile();
            else if (kw == "do") compileDo();
            else if (kw == "return") compileReturn();
            else break;
        }
    }

    void compileLet(){
        process("keyword","let"); 
        string name = tokens[idx].value; 
        process("identifier"); 
        bool isArray = false;
        if (peekIs("symbol","[")){
            isArray = true; 
            process("symbol","[");
            pushVar(name);
            compileExpression();
            process("symbol","]");
            vm.writeArithmetic("add");
        }

        process("symbol","="); 
        compileExpression();
        process("symbol",";");
        if (isArray){
            vm.writePop("temp", 0);
            vm.writePop("pointer", 1);
            vm.writePush("temp", 0);
            vm.writePop("that", 0);
        } else {
            popVar(name);
        }
    }

    void compileIf(){
        process("keyword","if"); 
        process("symbol","("); 
        compileExpression(); 
        process("symbol",")");
        int id = labelCount++;
        string elseLabel = className + "$IF_FALSE" + to_string(id);
        string endLabel = className + "$IF_END" + to_string(id);
        vm.writeArithmetic("not");
        vm.writeIf(elseLabel);
        process("symbol","{"); 
        compileStatements(); 
        process("symbol","}");
        vm.writeGoto(endLabel);
        vm.writeLabel(elseLabel);
        if (peekIs("keyword","else")){
            process("keyword","else"); 
            process("symbol","{"); 
            compileStatements(); 
            process("symbol","}");
        }
        vm.writeLabel(endLabel);
    }

    void compileWhile(){
        process("keyword","while"); 
        int id = labelCount++;
        string start = className + "$WHILE_EXP" + to_string(id);
        string end = className + "$WHILE_END" + to_string(id);
        vm.writeLabel(start);
        process("symbol","("); 
        compileExpression(); 
        process("symbol",")");
        vm.writeArithmetic("not");
        vm.writeIf(end);
        process("symbol","{"); 
        compileStatements(); 
        process("symbol","}");
        vm.writeGoto(start);
        vm.writeLabel(end);
    }

    void compileDo(){
        process("keyword","do"); 
        compileSubroutineCall(); 
        process("symbol",";");
        vm.writePop("temp", 0);
    }

    void compileReturn(){
        process("keyword","return");
        if (peekIs("symbol",";")){
            vm.writePush("constant", 0);
        } else {
            compileExpression();
        }
        process("symbol",";"); 
        vm.writeReturn();
    }

    void compileExpression(){
        compileTerm();
        while (peekIs("symbol") && (tokens[idx].value=="+"||tokens[idx].value=="-"||tokens[idx].value=="*"||tokens[idx].value=="/"||tokens[idx].value=="&"||tokens[idx].value=="|"||tokens[idx].value=="<"||tokens[idx].value==">"||tokens[idx].value=="=")){
            string op = tokens[idx].value; 
            process("symbol");
            compileTerm();
            emitOp(op);
        }
    }

    void compileTerm(){
        Token t = tokens[idx];
        if (t.type=="integerConstant"){
            vm.writePush("constant", stoi(t.value)); 
            advance();
        } 
        else if (t.type=="stringConstant"){
            string s = t.value; 
            advance();
            vm.writePush("constant", (int)s.size()); 
            vm.writeCall("String.new", 1);
            for (char c: s){ 
                vm.writePush("constant", (int)(unsigned char)c); 
                vm.writeCall("String.appendChar", 2); 
            }
        } 
        else if (t.type=="keyword"){
            if (t.value=="true"){ 
                vm.writePush("constant", 0); 
                vm.writeArithmetic("not"); 
            }
            else if (t.value=="false"||t.value=="null"){ 
                vm.writePush("constant", 0); 
            }
            else if (t.value=="this"){ 
                vm.writePush("pointer", 0);
            }
            else { 
                cerr<<"Unknown keyword constant "<<t.value<<"\n"; 
                exit(1); 
            }
            advance();
        } 
        else if (t.type=="identifier"){
            string name = t.value; 
            advance();
            if (peekIs("symbol","[")){
                process("symbol","["); 
                compileExpression(); 
                process("symbol","]");
                pushVar(name); 
                vm.writeArithmetic("add"); 
                vm.writePop("pointer", 1); 
                vm.writePush("that", 0);
            } 
            else if(peekIs("symbol","(") || peekIs("symbol",".")){
                idx--; 
                compileSubroutineCall();
            } 
            else {
                pushVar(name);
            }
        } 
        else if (t.type=="symbol" && t.value=="("){
            process("symbol","("); 
            compileExpression(); 
            process("symbol",")");
        } 
        else if (t.type=="symbol" && (t.value=="-"||t.value=="~")){
            string op = t.value; 
            advance(); 
            compileTerm(); 
            if (op=="-") vm.writeArithmetic("neg"); 
            else vm.writeArithmetic("not");
        } 
        else { 
            cerr<<"Unexpected term: "<<t.type<<" "<<t.value<<"\n"; 
            exit(1); 
        }
    }

    void compileSubroutineCall(){
        string name = tokens[idx].value; 
        process("identifier"); 
        int nArgs = 0; 
        string fullName;
        if (peekIs("symbol",".")){
            process("symbol","."); 
            string subName = tokens[idx].value; 
            process("identifier");
            if (st.kindOf(name) != ""){
                pushVar(name); 
                nArgs = 1; 
                fullName = st.typeOf(name) + "." + subName;
            } 
            else {
                fullName = name + "." + subName;
            }
        } 
        else 
        {
            fullName = className + "." + name;
            vm.writePush("pointer", 0); 
            nArgs = 1;
        }
        process("symbol","(");
        nArgs += compileExpressionList();
        process("symbol",")");
        vm.writeCall(fullName, nArgs);
    }

    int compileExpressionList(){
        if (peekIs("symbol",")")) return 0;
        int count = 0; 
        compileExpression(); 
        count++;
        while (peekIs("symbol",",")){ 
            process("symbol",","); 
            compileExpression(); 
            count++; 
        }
        return count;
    }

    void emitOp(const string& op){
        if (op == "+") vm.writeArithmetic("add");
        else if (op == "-") vm.writeArithmetic("sub");
        else if (op == "&") vm.writeArithmetic("and");
        else if (op == "|") vm.writeArithmetic("or");
        else if (op == "<") vm.writeArithmetic("lt");
        else if (op == ">") vm.writeArithmetic("gt");
        else if (op == "=") vm.writeArithmetic("eq");
        else if (op == "*") vm.writeCall("Math.multiply", 2);
        else if (op == "/") vm.writeCall("Math.divide", 2);
        else cerr<<"Unknown operator "<<op<<"\n";
    }

    void pushVar(const string& name){
        string kind = st.kindOf(name);
        int index = st.indexOf(name);
        if (kind == "static") vm.writePush("static", index);
        else if (kind == "field") vm.writePush("this", index);
        else if (kind == "arg") vm.writePush("argument", index);
        else if (kind == "var") vm.writePush("local", index);
        else { 
            cerr<<"Unknown variable "<<name<<"\n"; 
            exit(1); 
        }
    }

    void popVar(const string& name){
        string kind = st.kindOf(name);
        int index = st.indexOf(name);
        if (kind == "static") vm.writePop("static", index);
        else if (kind == "field") vm.writePop("this", index);
        else if (kind == "arg") vm.writePop("argument", index);
        else if (kind == "var") vm.writePop("local", index);
        else { 
            cerr<<"Unknown variable to pop "<<name<<"\n"; 
            exit(1); 
        }
    }
};

static inline bool hasJackExtension(const fs::path& p){
    if (!p.has_extension()) return false;
    string ext = p.extension().string();
    for (char& c : ext) c = (char)tolower((unsigned char)c);
    return ext == ".jack";
}

int compileSingleFile(const fs::path& inPath){
    ifstream infile(inPath);
    if (!infile.is_open()){
        return 1;
    }
    string content((istreambuf_iterator<char>(infile)), istreambuf_iterator<char>());
    infile.close();

    vector<Token> tokens = tokenize(content);

    string outputFile = makeOutputFileName(inPath);
    ofstream out(outputFile);
    if (!out.is_open()){
        cerr << "Cannot open output " << outputFile << "\n";
        return 1;
    }

    VMWriter vm(out);
    SymbolTable st;
    CompilationEngine engine(tokens, vm, st);

    engine.compile();
    out.close();
    cout << "VM output written to: " << outputFile << "\n";
    return 0;
}

int compilePath(const fs::path& input){
    error_code ec;
    if (!fs::exists(input, ec)){
        return 1;
    }

    if (fs::is_regular_file(input)){
        if (!hasJackExtension(input)){
            return 1;
        }
        return compileSingleFile(input);
    }

    if (fs::is_directory(input)){
        int filesProcessed = 0;
        for (const auto& entry : fs::directory_iterator(input)){
            if (entry.is_regular_file() && hasJackExtension(entry.path())){
                int rc = compileSingleFile(entry.path());
                if (rc != 0) return rc;
                filesProcessed++;
            }
        }
        if (filesProcessed == 0){
            return 1;
        }
        return 0;
    }

    return 1;
}

int main(int argc, char* argv[]){
    if (argc < 2){
        return 1;
    }
    fs::path input(argv[1]);
    return compilePath(input);
}
