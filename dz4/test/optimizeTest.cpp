
#include <gtest/gtest.h>

#include "dfa/dfa.hpp"
#include "ir/IR.hpp"
#include "parser/parser.hpp"
#include "semantic_analyzer/semanticAnalyzer.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using Env = std::map<std::string, long long>;

static DFA loadTestDFA()
{
    DFA dfa;
    const std::vector<std::string> paths = { CONFIG_PATH "/resources/lexer.dfa" };

    for (const auto& path : paths) {
        if (loadDFA(dfa, path))
            return dfa;
    }

    throw std::runtime_error(
        "Cannot load lexer DFA. Run tests from the project root or "
        "configure the path to resources/lexer.dfa.");
}

static IRProgram compileSource(const std::string& source)
{
    static DFA dfa = loadTestDFA();

    Parser parser(source, dfa);
    auto ast = parser.parseModule();

    if (!ast)
        throw std::runtime_error("Parser returned an empty AST");

    if (!parser.errors.empty())
        throw std::runtime_error("Funny source contains syntax errors");

    SemanticAnalyzer semantic(*ast);
    if (!semantic.analyze()) {
        std::string message = "Semantic analysis failed:";
        for (const auto& error : semantic.errors())
            message += "\n" + error;
        throw std::runtime_error(message);
    }

    IRGenerator generator;
    return generator.generate(*ast);
}

static OptimizationOptions allOptimizations()
{
    OptimizationOptions options;
    options.constantPropagation = true;
    options.algebraicSimplification = true;
    options.commonSubexpressionElimination = true;
    options.deadCodeElimination = true;
    return options;
}

static IRProgram optimizeProgram(IRProgram program)
{
    program.optimize(allOptimizations());
    program.buildRegisterAllocation();
    return program;
}

static size_t instructionCount(const IRProgram& program)
{
    return std::count_if(program.instructions.begin(),
                         program.instructions.end(),
                         [](const IRInstruction& instruction) {
                             return instruction.opcode != "nop";
                         });
}

static size_t temporaryCount(const IRProgram& program)
{
    std::set<std::string> temporaries;
    auto collect = [&](const IROperand& operand) {
        if (operand.kind == IROperand::Kind::Temporary)
            temporaries.insert(operand.text);
    };

    for (const auto& instruction : program.instructions) {
        collect(instruction.dst);
        collect(instruction.a);
        collect(instruction.b);
    }
    return temporaries.size();
}

static size_t colorCount(const IRProgram& program)
{
    std::set<int> colors;
    for (const auto& entry : program.registerColors)
        colors.insert(entry.second);
    return colors.size();
}

static long long valueOf(const IROperand& operand, const Env& env)
{
    if (operand.kind == IROperand::Kind::Immediate)
        return operand.constant();

    if (operand.kind == IROperand::Kind::None)
        throw std::runtime_error("Attempt to read an empty IR operand");

    auto it = env.find(operand.text);
    if (it == env.end())
        throw std::runtime_error("Undefined IR value: " + operand.text);

    return it->second;
}

static bool isComparison(const std::string& op)
{
    return op == "==" || op == "!=" || op == ">" || op == "<" || op == ">="
           || op == "<=";
}

static Env executeIR(const IRProgram& program)
{
    Env env;
    std::map<std::string, size_t> labels;

    for (size_t i = 0; i < program.instructions.size(); ++i) {
        const auto& instruction = program.instructions[i];
        if (instruction.opcode == "label")
            labels[instruction.dst.text] = i;
    }

    auto target = [&](const IROperand& label) -> size_t {
        auto it = labels.find(label.text);
        if (it == labels.end())
            throw std::runtime_error("Unknown IR label: " + label.text);
        return it->second;
    };

    size_t pc = 0;
    size_t steps = 0;
    const size_t maxSteps = 100000;

    while (pc < program.instructions.size()) {
        if (++steps > maxSteps)
            throw std::runtime_error("IR execution step limit exceeded");

        const auto& instruction = program.instructions[pc];
        const std::string& op = instruction.opcode;

        if (op == "nop" || op == "label" || op == "param") {
            ++pc;
            continue;
        }

        if (op == "copy" || op == "const") {
            env[instruction.dst.text] = valueOf(instruction.a, env);
        }
        else if (op == "+" || op == "add") {
            env[instruction.dst.text] =
                valueOf(instruction.a, env) + valueOf(instruction.b, env);
        }
        else if (op == "-" || op == "sub") {
            env[instruction.dst.text] =
                valueOf(instruction.a, env) - valueOf(instruction.b, env);
        }
        else if (op == "*" || op == "mul") {
            env[instruction.dst.text] =
                valueOf(instruction.a, env) * valueOf(instruction.b, env);
        }
        else if (op == "/" || op == "div") {
            const long long divisor = valueOf(instruction.b, env);
            if (divisor == 0)
                throw std::runtime_error("Division by zero");
            env[instruction.dst.text] = valueOf(instruction.a, env) / divisor;
        }
        else if (isComparison(op)) {
            const long long a = valueOf(instruction.a, env);
            const long long b = valueOf(instruction.b, env);
            bool result = false;
            if (op == "==")
                result = a == b;
            if (op == "!=")
                result = a != b;
            if (op == ">")
                result = a > b;
            if (op == "<")
                result = a < b;
            if (op == ">=")
                result = a >= b;
            if (op == "<=")
                result = a <= b;
            env[instruction.dst.text] = result ? 1 : 0;
        }
        else if (op == "and" || op == "or") {
            const bool a = valueOf(instruction.a, env) != 0;
            const bool b = valueOf(instruction.b, env) != 0;
            env[instruction.dst.text] =
                (op == "and" ? (a && b) : (a || b)) ? 1 : 0;
        }
        else if (op == "implies") {
            const bool a = valueOf(instruction.a, env) != 0;
            const bool b = valueOf(instruction.b, env) != 0;
            env[instruction.dst.text] = (!a || b) ? 1 : 0;
        }
        else if (op == "br") {
            pc = target(valueOf(instruction.a, env) != 0 ? instruction.dst
                                                         : instruction.b);
            continue;
        }
        else if (op == "jmp") {
            pc = target(instruction.dst);
            continue;
        }
        else if (op == "return") {

            std::string name;
            size_t resultIndex = 0;
            auto flush = [&]() {
                if (!name.empty()) {
                    auto it = env.find(name);
                    if (it == env.end())
                        throw std::runtime_error("Undefined return variable: "
                                                 + name);
                    env["$return" + std::to_string(resultIndex++)] = it->second;
                    name.clear();
                }
            };
            for (char c : instruction.extra) {
                if (std::isalnum(static_cast<unsigned char>(c)) || c == '_')
                    name += c;
                else
                    flush();
            }
            flush();
            return env;
        }
        else if (op == "assert" || op == "assume") {
            if (valueOf(instruction.a, env) == 0)
                throw std::runtime_error(op + " failed");
        }
        else {
            throw std::runtime_error("Unsupported IR opcode in test VM: " + op);
        }

        ++pc;
    }

    throw std::runtime_error("IR execution finished without return");
}

static void expectEquivalent(const IRProgram& before, const IRProgram& after)
{
    const Env original = executeIR(before);
    const Env optimized = executeIR(after);

    EXPECT_EQ(original.count("$return0"), optimized.count("$return0"));
    EXPECT_EQ(original.count("$return1"), optimized.count("$return1"));
    if (original.count("$return0") && optimized.count("$return0"))
        EXPECT_EQ(original.at("$return0"), optimized.at("$return0"));
    if (original.count("$return1") && optimized.count("$return1"))
        EXPECT_EQ(original.at("$return1"), optimized.at("$return1"));
}

TEST(IROptimizationTests, ConstantFolding)
{
    const std::string source = R"(
        calculate() returns result:int {
            a = 5;
            b = 3;
            result = a + b;
        }
    )";

    IRProgram before = compileSource(source);
    IRProgram after = optimizeProgram(before);

    expectEquivalent(before, after);
    EXPECT_EQ(executeIR(after).at("$return0"), 8);
    EXPECT_LT(instructionCount(after), instructionCount(before));
}

TEST(IROptimizationTests, ConstantPropagationThroughCopy)
{
    const std::string source = R"(
        calculate() returns result:int {
            x = 5;
            result = x + 2;
        }
    )";

    IRProgram before = compileSource(source);
    IRProgram after = optimizeProgram(before);

    expectEquivalent(before, after);
    EXPECT_EQ(executeIR(after).at("$return0"), 7);
}

TEST(IROptimizationTests, AlgebraicSimplification)
{
    const std::string source = R"(
        calculate() returns result:int {
            x = 10;
            y = x + 0;
            result = y * 1;
        }
    )";

    IRProgram before = compileSource(source);
    IRProgram after = optimizeProgram(before);

    expectEquivalent(before, after);
    EXPECT_EQ(executeIR(after).at("$return0"), 10);
    EXPECT_LE(instructionCount(after), instructionCount(before));
}

TEST(IROptimizationTests, CommonSubexpressionElimination)
{
    const std::string source = R"(
        calculate() returns result:int {
            a = 4;
            b = 6;
            x = a + b;
            y = a + b;
            result = x + y;
        }
    )";

    IRProgram before = compileSource(source);
    IRProgram after = optimizeProgram(before);

    expectEquivalent(before, after);
    EXPECT_EQ(executeIR(after).at("$return0"), 20);
    EXPECT_LT(instructionCount(after), instructionCount(before));
}

TEST(IROptimizationTests, DeadCodeEliminationPreservesReturn)
{
    const std::string source = R"(
        calculate() returns result:int {
            unused = 100;
            a = 7;
            result = a + 3;
        }
    )";

    IRProgram before = compileSource(source);
    IRProgram after = optimizeProgram(before);

    expectEquivalent(before, after);
    EXPECT_EQ(executeIR(after).at("$return0"), 10);
    EXPECT_LT(instructionCount(after), instructionCount(before));
    ASSERT_FALSE(after.instructions.empty());
    EXPECT_EQ(after.instructions.back().opcode, "return");
}

TEST(IROptimizationTests, IfTrueBranch)
{
    const std::string source = R"(
        choose() returns result:int {
            if (1 == 1) {
                result = 7;
            } else {
                result = 9;
            }
        }
    )";

    IRProgram before = compileSource(source);
    IRProgram after = optimizeProgram(before);

    expectEquivalent(before, after);
    EXPECT_EQ(executeIR(after).at("$return0"), 7);
}

TEST(IROptimizationTests, IfFalseBranch)
{
    const std::string source = R"(
        choose() returns result:int {
            if (1 == 0) {
                result = 5;
            } else {
                result = 7;
            }
        }
    )";

    IRProgram before = compileSource(source);
    IRProgram after = optimizeProgram(before);

    expectEquivalent(before, after);
    EXPECT_EQ(executeIR(after).at("$return0"), 7);
}

TEST(IROptimizationTests, WhileLoop)
{
    const std::string source = R"(
        sum_to_three() returns result:int {
            i = 0;
            result = 0;
            while (i < 3) {
                result = result + i;
                i = i + 1;
            }
        }
    )";

    IRProgram before = compileSource(source);
    IRProgram after = optimizeProgram(before);

    expectEquivalent(before, after);
    EXPECT_EQ(executeIR(after).at("$return0"), 3);
}

TEST(IROptimizationTests, DivisionByZeroIsNotFolded)
{
    const std::string source = R"(
        divide() returns result:int {
            result = 10 / 0;
        }
    )";

    IRProgram before = compileSource(source);
    IRProgram after = optimizeProgram(before);

    EXPECT_THROW(executeIR(before), std::runtime_error);
    EXPECT_THROW(executeIR(after), std::runtime_error);

    const auto division = std::find_if(after.instructions.begin(),
                                       after.instructions.end(),
                                       [](const IRInstruction& instruction) {
                                           return instruction.opcode == "/";
                                       });
    EXPECT_NE(division, after.instructions.end());
}
