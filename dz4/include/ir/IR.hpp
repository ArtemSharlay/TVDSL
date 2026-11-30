#pragma once
#include "ast/AST.hpp"
#include "ast/Declaration.hpp"
#include "ast/Expression.hpp"
#include "ast/Predicate.hpp"
#include "ast/Statement.hpp"
#include <iosfwd>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct IROperand
{
    enum class Kind
    {
        None,
        Immediate,
        Variable,
        Temporary,
        Label
    } kind = Kind::None;
    std::string text;
    static IROperand imm(long long v)
    {
        return { Kind::Immediate, std::to_string(v) };
    }
    static IROperand var(std::string v)
    {
        return { Kind::Variable, std::move(v) };
    }
    static IROperand temp(std::string v)
    {
        return { Kind::Temporary, std::move(v) };
    }
    static IROperand label(std::string v)
    {
        return { Kind::Label, std::move(v) };
    }
    bool isConstant() const
    {
        return kind == Kind::Immediate;
    }
    long long constant() const
    {
        return std::stoll(text);
    }
    std::string str() const;
};

struct IRInstruction
{
    std::string opcode;
    IROperand dst, a, b;
    std::string extra;
    int row = -1, col = -1;
    bool hasSideEffects() const;
    std::string str() const;
};

struct BasicBlock
{
    int id = 0;
    std::vector<IRInstruction> instructions;
    std::vector<int> successors, predecessors;
    std::set<std::string> use, def, liveIn, liveOut;
};

struct ControlFlowGraph
{
    std::vector<BasicBlock> blocks;
    std::string toDot() const;
    void computeLiveness();
    std::map<std::string, std::set<std::string>> interferenceGraph() const;
    std::map<std::string, int> colorTemporaries() const;
};

struct OptimizationOptions
{
    bool constantPropagation = true;
    bool algebraicSimplification = true;
    bool deadCodeElimination = true;
    bool commonSubexpressionElimination = true;
};

class IRProgram
{
public:
    std::vector<IRInstruction> instructions;
    ControlFlowGraph cfg;
    std::string toString() const;
    std::string toJson() const;
    void buildCFG();
    void optimize(const OptimizationOptions& options = { });
    void buildRegisterAllocation();
    std::map<std::string, int> registerColors;
};

class IRGenerator
{
public:
    IRProgram generate(const  Module& module);

private:
    IRProgram program_;
    int nextTemp_ = 0, nextLabel_ = 0;
    std::string temp();
    std::string label();
    IROperand expression(const Expression* expr);
    IROperand predicate(const Predicate* pred);
    void statement(const  Statement* stmt);
    void function(const  FunctionDecl& fn);
    void emit(std::string op,
              IROperand dst = { },
              IROperand a = { },
              IROperand b = { },
              std::string extra = { },
              const  Node* node = nullptr);
};
