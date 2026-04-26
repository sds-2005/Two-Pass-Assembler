/*
  ARCHITECTURE OVERVIEW 

   We have a tiny made-up CPU with:
     - 4 general-purpose registers: R0, R1, R2, R3
     - 256 bytes of memory (addresses 0x00 to 0xFF)
     - A program counter (PC), a flags register (zero flag, carry flag)
 
   Each instruction encodes into exactly 2 bytes:
     Byte 0 = opcode  (what operation)
     Byte 1 = operand (register number / immediate value / address)
 
 
   PASS 1 — "Scout run"
     Walk every line, count bytes, build a symbol table:
 
   PASS 2 — "Emit run"
     Walk every line again.
     And generate the binary code byte by byte 
 
 
   INSTRUCTION SET  (our custom ISA) -:

   Mnemonic          Encoding (hex)     Description
   ─────────────────────────────────────────────────────────
   MOV  Rd, #imm     [0x01, imm]        Rd = immediate value
   MOV  Rd, Rs       [0x02, (d<<2)|s]   Rd = Rs  (register copy)
   ADD  Rd, Rs       [0x03, (d<<2)|s]   Rd = Rd + Rs
   SUB  Rd, Rs       [0x04, (d<<2)|s]   Rd = Rd - Rs
   AND  Rd, Rs       [0x05, (d<<2)|s]   Rd = Rd & Rs
   OR   Rd, Rs       [0x06, (d<<2)|s]   Rd = Rd | Rs
   JMP  addr/label   [0x07, addr]       PC = addr
   JZ   addr/label   [0x08, addr]       if zero_flag: PC = addr
   JC   addr/label   [0x09, addr]       if carry_flag: PC = addr
   LOAD Rd, addr     [0x0A, addr]       Rd = mem[addr]  (uses R0 as dest implicitly encoded in byte1 upper bits)
   STORE Rs, addr    [0x0B, addr]       mem[addr] = Rs
   PUSH Rs           [0x0C, s]          stack push
   POP  Rd           [0x0D, d]          stack pop
   CALL addr/label   [0x0E, addr]       push PC, JMP addr
   RET               [0x0F, 0x00]       pop PC
   HALT              [0xFF, 0x00]       stop execution
 
   Registers:  R0=0, R1=1, R2=2, R3=3
 
   Directives (not instructions, handled by assembler):
     .org  N       — set current address to N
     .db   N       — emit one raw byte N into output
     label:        — define a label at current address
     ; comment     — rest of line is ignored
 
 */

#include <bits/stdc++.h>
using namespace std;

void remove_comments(string &line)
{
    if (line.empty()) 
    return;

    // number of useful characters before comment
    int num_char = 0;
    for (char c : line)
    {
        if (c == ';') 
        break;

        num_char++;
    }
    line = line.substr(0, num_char);

    return;
}

void trim_bothSides(string &line)
{
    if (line.empty()) 
    return;

    int start = 0;
    int end = line.size() - 1;

    while (start <= end && (line[start] == ' ' || line[start] == '\t'))
    start++;

    while (end >= start && (line[end] == ' ' || line[end] == '\t'))
    end--;

    if (start > end) 
    {
        line = ""; 
        return;
    }

    line = line.substr(start, end - start + 1);
}

class assembler
{
private:
    // program counter initially 0
    int pc = 0;

    // stores lines of .asm file
    vector<string> src_file_lines;

    // symbol table maps labels to addresses
    unordered_map<string, int> symbol_table;

    // output of pass 2 i.e final binary output byte by byte
    vector<uint8_t> output;

public:
    // load and store the lines of .asm file
    void loadSourceFile(int file_num);

    // standardize the lines
    void processLines();

    // pass 1 to make the symbol table
    void pass1();

    // pass 2 to generate the binary output
    void pass2();

    void reset_pc()
    { 
        pc = 0;
    }

    // helper functions for pass 2

    // 1. this one used to give back register number
    int parseReg(string token, int lineNum);

    // 2. this gives back the literal value
    // it may be used as an address or a value depending on #
    int parseLiteral(string token, int lineNum);

    // 3. used for finding address pointed by labels
    uint8_t resolveAddr(string token, int lineNum);

    // 4. core function of pass 2 that encodes the .asm code into binary instructions
    // takes in a cleaned line, encodes it and then pushes 2 bytes into output
    void encodeInstruction(string line, int lineNum);

    // produces the binary file
    void writeBinary(string file_path);

    // prints symbol table (used in verbose mode)
    void printSymbolTable();

    // hex dump for debugging
    void hexDump();

    // final run/assemble function
    void assemble(int file_num, string out_path, bool verbose = false);
};


int assembler::parseReg(string token, int lineNum)
{
    // need at least 2 chars eg. "R0"
    if (token.size() < 2)
    throw runtime_error("Line " + to_string(lineNum) + ": invalid register '" + token + "'");

    transform(token.begin(), token.end(), token.begin(), ::toupper);

    if (token[0] == 'R')
    {
        int reg = token[1] - '0';

        if (reg >= 0 && reg <= 3)
        return reg;

        throw runtime_error("Line " + to_string(lineNum) + ": invalid register number '" + token + "'");
    }
    throw runtime_error("Line " + to_string(lineNum) + ": expected register, got '" + token + "'");
}

int assembler::parseLiteral(string token, int lineNum)
{
    if (token.empty())
    throw runtime_error("Line " + to_string(lineNum) + ": expected a number");

    // strip leading '#' if present (immediate prefix)
    if (token[0] == '#')
    token = token.substr(1);

    int value;
    try
    {
        if (token.size() > 2 && token[0] == '0' && tolower(token[1]) == 'x')
        {
            // hex value
            value = stoi(token, nullptr, 16);
        }
        else if (token.size() > 2 && token[0] == '0' && tolower(token[1]) == 'b')
        {
            // binary value
            value = stoi(token.substr(2), nullptr, 2);
        }
        else
        {
            // default decimal value
            value = stoi(token, nullptr, 10);
        }
    }
    catch (...)
    {
        throw runtime_error("Line " + to_string(lineNum) + ": bad literal '" + token + "'");
    }

    if (value < 0 || value > 255)
    throw runtime_error("Line " + to_string(lineNum) + ": literal out of byte range");

    return value;
}

uint8_t assembler::resolveAddr(string token, int lineNum)
{
    string up = token;
    transform(up.begin(), up.end(), up.begin(), ::toupper);

    // check if token is a known label
    if (symbol_table.find(up) != symbol_table.end())
    return (uint8_t)symbol_table[up];

    // otherwise treat as numeric literal
    return (uint8_t)parseLiteral(token, lineNum);
}

void assembler::encodeInstruction(string line, int lineNum)
{
    istringstream ss(line);
    uint8_t bytes[2] = {0, 0};

    // helper lambda: reads next token and strips trailing comma
    // so "R1," becomes "R1"
    auto readTok = [&]() -> string 
    {
        string t;
        ss >> t;
        if (!t.empty() && t.back() == ',')
        t.pop_back();
        return t;
    };

    string mnem = readTok();
    transform(mnem.begin(), mnem.end(), mnem.begin(), ::toupper);

    // 1. MOV instructions
    // a) MOV Rd, #imm  →  bytes[0] = 0x01 | (d<<6),  bytes[1] = imm
    // b) MOV Rd, Rs    →  bytes[0] = 0x02, bytes[1] = (d<<2)|s
    if (mnem == "MOV")
    {
        string dst = readTok();   // e.g. "R1"
        string src = readTok();   // e.g. "#5" or "R2"

        int d = parseReg(dst, lineNum);

        // if src starts with '#' or a digit → immediate
        if (src[0] == '#' || isdigit((unsigned char)src[0]))
        {
            int imm = parseLiteral(src, lineNum);
            bytes[0] = (uint8_t)(0x01 | (d << 6));
            bytes[1] = (uint8_t)imm;
        }
        else
        {
            int s = parseReg(src, lineNum);
            bytes[0] = 0x02;
            bytes[1] = (uint8_t)((d << 2) | s);
        }
    }

    // 2. ADD / SUB / AND / OR instructions
    // bytes[0] = opcode,  bytes[1] = (d<<2)|s
    else if (mnem == "ADD" || mnem == "SUB" || mnem == "AND" || mnem == "OR")
    {
        string dst = readTok();
        string src = readTok();

        int d = parseReg(dst, lineNum);
        int s = parseReg(src, lineNum);

        uint8_t opcode = (mnem == "ADD") ? 0x03 : (mnem == "SUB") ? 0x04 : (mnem == "AND") ? 0x05 : 0x06;

        bytes[0] = opcode;
        bytes[1] = (uint8_t)((d << 2) | s);
    }

    // 3. JMP / JZ / JC / CALL instructions
    // bytes[0] = opcode,  bytes[1] = resolved address
    else if (mnem == "JMP" || mnem == "JZ" || mnem == "JC" || mnem == "CALL")
    {
        string target = readTok();   // label name or numeric address

        uint8_t opcode = (mnem == "JMP") ? 0x07 : (mnem == "JZ") ? 0x08 : (mnem == "JC") ? 0x09 : 0x0E;

        bytes[0] = opcode;
        bytes[1] = resolveAddr(target, lineNum);  // looks up symbol table
    }

    // 4. LOAD Rd, addr instructions
    // bytes[0] = 0x0A
    // bytes[1] = (d<<6) | (addr & 0x3F)
    // upper 2 bits of byte1 = dest register
    // lower 6 bits of byte1 = address (0-63 range)
    else if (mnem == "LOAD")
    {
        string dst  = readTok();
        string addr = readTok();

        int d = parseReg(dst, lineNum);
        uint8_t a = resolveAddr(addr, lineNum);

        bytes[0] = 0x0A;
        bytes[1] = (uint8_t)((d << 6) | (a & 0x3F));
    }

    // 5. STORE Rs, addr instructions
    // same packing as LOAD but for source register
    else if (mnem == "STORE")
    {
        string src  = readTok();
        string addr = readTok();

        int s = parseReg(src, lineNum);
        uint8_t a = resolveAddr(addr, lineNum);

        bytes[0] = 0x0B;
        bytes[1] = (uint8_t)((s << 6) | (a & 0x3F));
    }

    // 6. PUSH / POP instructions
    else if (mnem == "PUSH")
    {
        int s = parseReg(readTok(), lineNum);
        bytes[0] = 0x0C;
        bytes[1] = (uint8_t)s;
    }
    else if (mnem == "POP")
    {
        int d = parseReg(readTok(), lineNum);
        bytes[0] = 0x0D;
        bytes[1] = (uint8_t)d;
    }

    // 7. RET instruction
    else if (mnem == "RET")
    {
        bytes[0] = 0x0F;
        bytes[1] = 0x00;
    }

    // 8. HALT instruction
    else if (mnem == "HALT")
    {
        bytes[0] = 0xFF;
        bytes[1] = 0x00;
    }

    else
    {
        throw runtime_error("Line " + to_string(lineNum) + ": unknown mnemonic '" + mnem + "'");
    }

    // push both encoded bytes into the output vector
    output.push_back(bytes[0]);
    output.push_back(bytes[1]);
}

void assembler::loadSourceFile(int file_num)
{
    string file_path = (file_num == 1) ? "Program1.asm" : "Program2.asm";

    ifstream file(file_path);

    if (!file.is_open()) 
    { 
        cout << "Error opening file\n"; 
        exit(1);
    }

    string line;
    while (getline(file, line))
    src_file_lines.push_back(line);

    file.close();
    return;
}

void assembler::processLines()
{
    for (string &line : src_file_lines)
    {
        // 1. remove any comment in the line
        remove_comments(line);

        // 2. trim from both sides
        trim_bothSides(line);
    }
    return;
}

void assembler::pass1()
{
    int line_number = 0;
    for (string &line : src_file_lines)
    {
        line_number++;

        // 1. empty line
        if (line.empty()) 
        continue;

        // 2. label
        if (line.back() == ':')
        {
            string label = line.substr(0, line.size() - 1);
            transform(label.begin(), label.end(), label.begin(), ::toupper);

            if (symbol_table.count(label))
            throw runtime_error("Line " + to_string(line_number) + ": duplicate label " + label);

            symbol_table[label] = pc;
            continue;
        }

        // check if directive or instruction
        istringstream ss(line);
        string mnem;
        ss >> mnem;
        transform(mnem.begin(), mnem.end(), mnem.begin(), ::toupper);

        // 3. directive
        if (mnem == ".ORG")
        {
            string second_word; 
            ss >> second_word;

            int addr;
            if (second_word.size() > 2 && second_word[0] == '0' && tolower(second_word[1]) == 'x')
            addr = stoi(second_word, nullptr, 16);
            else if (second_word.size() > 2 && second_word[0] == '0' && tolower(second_word[1]) == 'b')
            addr = stoi(second_word.substr(2), nullptr, 2);
            else
            addr = stoi(second_word, nullptr, 10);

            pc = addr;
        }
        else if (mnem == ".DB")
        {
            pc += 1;
        }
        // 4. instruction
        else
        {
            pc += 2;
            if (pc > 256)
            throw runtime_error("Line " + to_string(line_number) + ": pc out of memory limits");
        }
    }
}

void assembler::pass2()
{
    reset_pc();

    int line_number = 0;
    for (string &line : src_file_lines)
    {
        line_number++;

        if (line.empty()) 
        continue;

        // if label skip
        if (line.back() == ':') 
        continue;

        //directive or instruction?
        istringstream ss(line);
        string mnem;
        ss >> mnem;

        transform(mnem.begin(), mnem.end(), mnem.begin(), ::toupper);

        if (mnem == ".ORG")
        {
            string second_word;
            ss >> second_word;

            int addr;
            if (second_word.size() > 2 && second_word[0] == '0' && tolower(second_word[1]) == 'x')
            addr = stoi(second_word, nullptr, 16);
            else if (second_word.size() > 2 && second_word[0] == '0' && tolower(second_word[1]) == 'b')
            addr = stoi(second_word.substr(2), nullptr, 2);
            else
            addr = stoi(second_word, nullptr, 10);

            // pad output with zeros up to the new address
            while ((int)output.size() < addr)
            output.push_back(0x00);

            pc = addr;
        }
        else if (mnem == ".DB")
        {
            // parse the byte value and push it
            string second_word;
            ss >> second_word;
            int val = parseLiteral(second_word, line_number);
            output.push_back((uint8_t)val);
            pc += 1;
        }
        else
        {
            // instruction encoding
            encodeInstruction(line, line_number);
            pc += 2;

            if (pc > 256)
            throw runtime_error("Line " + to_string(line_number) + ": pc out of memory limits");
        }
    }
}

void assembler::writeBinary(string file_path)
{
    ofstream file(file_path, ios::binary);

    if (!file.is_open())
    throw runtime_error("Cannot open output file: " + file_path);

    file.write(reinterpret_cast<const char*>(output.data()), output.size());
    file.close();
    return;
}

void assembler::printSymbolTable()
{
    cout << "\n-- Symbol Table --\n";

    if (symbol_table.empty()) 
    { 
        cout << "  (empty)\n"; 
        return; 
    }

    // sort by address for clean output
    vector<pair<string,int>> syms(symbol_table.begin(), symbol_table.end());
    sort(syms.begin(), syms.end(), [](auto &a, auto &b){ return a.second < b.second; });

    for (auto &s : syms)
        cout << "  " << left << setw(20) << setfill(' ') << s.first
             << "0x" << hex << setw(2) << setfill('0') << s.second << dec << "\n";

    cout << "------------------\n\n";
}

void assembler::hexDump()
{
    cout << "\n-- Hex Dump --\n";
    cout << "Address | Bytes\n";

    int addr = 0;
    for (int i = 0; i < (int)output.size(); i += 2)
    {
        // use printf instead of cout for reliable hex formatting
        printf("0x%02x  |  %02x", addr, output[i]);

        if (i + 1 < (int)output.size())
        printf(" %02x", output[i + 1]);

        printf("\n");
        addr += 2;
    }
    cout << "--------------\n\n";
}

void assembler::assemble(int file_num, string out_path, bool verbose)
{
    loadSourceFile(file_num);   // step 1a - load
    processLines();             // step 1b - clean
    pass1();                    // step 2  - symbol table
    pass2();                    // step 3  - encode  (reset_pc() called inside pass2)
    writeBinary(out_path);      // step 4  - write file

    if (verbose)
    {
        printSymbolTable();
        hexDump();
    }

    cout << "[OK] " << dec << output.size() << " bytes written to " << out_path << "\n";
}

int main(int argc, char* argv[])
{
    // argv[1] = file number (1 or 2)
    // argv[2] = output path e.g. "output.bin"
    // argv[3] = --verbose (optional)

    // check argc before accessing argv
    if (argc < 3)
    {
        cerr << "Usage: ./assembler <file_num (1 or 2)> <output.bin> [--verbose]\n";
        return 1;
    }

    bool verbose = (argc >= 4 && string(argv[3]) == "--verbose");

    try
    {
        assembler a;
        a.assemble(atoi(argv[1]), argv[2], verbose);
    }
    catch (const exception &e)
    {
        cerr << "[ERROR] " << e.what() << "\n";
        return 1;
    }
    return 0;
}