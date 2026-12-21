#include "dfa/dfa.hpp"
#include "ir/IR.hpp"
#include "parser/Parser.hpp"
#include "semantic_analyzer/SemanticAnalyzer.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

static std::string readFile(const std::string& path)
{
    std::ifstream in(path);
    if (!in)
        throw std::runtime_error("cannot open input file: " + path);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

static void writeFile(const std::string& path, const std::string& value)
{
    std::ofstream out(path);
    if (!out)
        throw std::runtime_error("cannot write: " + path);
    out << value;
}


static size_t instructionCount(const IRProgram& p)
{
    return std::count_if(
        p.instructions.begin(),
        p.instructions.end(),
        [](const IRInstruction& i) { return i.opcode != "nop"; });
}

static size_t temporaryCount(const IRProgram& p)
{
    std::set<std::string> temps;

    auto collect = [&](const IROperand& x) {
        if (x.kind == IROperand::Kind::Temporary)
            temps.insert(x.text);
    };

    for (const auto& i : p.instructions) {
        collect(i.dst);
        collect(i.a);
        collect(i.b);
    }

    return temps.size();
}

int countColors(const IRProgram& program)
{
    std::unordered_set<int> colors;

    for (const auto& [temp, color] : program.registerColors) {
        colors.insert(color);
    }

    return static_cast<int>(colors.size());
}


int main(int argc, char** argv)
{
    try {
        std::string input = CONFIG_PATH  "/programm.funny";
        std::string prefix = CONFIG_PATH "/output";
        DFA dfa;
        if (!loadDFA(dfa, CONFIG_PATH "/resources/lexer.dfa")) {
            std::cerr << "cannot load resources/lexer.dfa\n";
            return 1;
        }
        auto source = readFile(input);
        Parser parser(source, dfa);
        auto ast = parser.parseModule();
        if (!ast || !parser.errors.empty()) {
            std::cerr << "parsing failed\n";
            return 1;
        }
        SemanticAnalyzer semantic(*ast);
        if (!semantic.analyze()) {
            semantic.printErrors(std::cerr);
            return 1;
        }
        IRGenerator generator;
        auto ir = generator.generate(*ast);
        writeFile(prefix + ".before.ir", ir.toString());
        writeFile(prefix + ".before.json", ir.toJson());

        const size_t instructionsBefore = instructionCount(ir);
        const size_t temporariesBefore = temporaryCount(ir);

        ir.buildCFG();
        writeFile(prefix + ".before.cfg.dot", ir.cfg.toDot());
        OptimizationOptions options;
        for (int i = 1; i < argc; ++i) {
            std::string flag = argv[i];
            if (flag == "--no-const")
                options.constantPropagation = false;
            else if (flag == "--no-algebra")
                options.algebraicSimplification = false;
            else if (flag == "--no-dce")
                options.deadCodeElimination = false;
            else if (flag == "--no-cse")
                options.commonSubexpressionElimination = false;
        }

        ir.optimize(options);
        ir.buildRegisterAllocation();
        const size_t instructionsAfter = instructionCount(ir);
        const size_t temporariesAfter = temporaryCount(ir);
        const size_t colorsAfter = countColors(ir);
        std::cout << "Instructions before: " << instructionsBefore << '\n';
        std::cout << "Instructions after: " << instructionsAfter << '\n';
        std::cout << "Temporaries before: " << temporariesBefore << '\n';
        std::cout << "Temporaries after: " << temporariesAfter << '\n';
        std::cout << "Register colors: " << colorsAfter << '\n';
        
        writeFile(prefix + ".after.ir", ir.toString());
        writeFile(prefix + ".after.json", ir.toJson());
        writeFile(prefix + ".cfg.dot", ir.cfg.toDot());
        std::ostringstream regs;
        for (auto& [t, c] : ir.registerColors)
            regs << t << " -> r" << c << '\n';
        writeFile(prefix + ".registers.txt", regs.str());
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
