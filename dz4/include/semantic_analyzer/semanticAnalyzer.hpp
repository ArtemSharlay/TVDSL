#pragma once

#include "ast/AST.hpp"
#include "ast/Declaration.hpp"
#include "ast/Expression.hpp"
#include "ast/Predicate.hpp"
#include "ast/Statement.hpp"

#include <iosfwd>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class SemanticAnalyzer
{
public:
    explicit SemanticAnalyzer(Module& module);

    bool analyze();

    const std::vector<std::string>& errors() const noexcept;
    void printErrors(std::ostream& out) const;

private:
    struct Symbol
    {
        SemanticType type = SemanticType::Unknown;

        VariableDecl* declaration = nullptr;

        bool inferable = false;
    };

    struct FunctionInfo
    {
        std::vector<SemanticType> parameterTypes;
        std::vector<SemanticType> returnTypes;
    };

    struct FormulaInfo
    {
        std::vector<SemanticType> parameterTypes;
    };

    Module& module_;

    std::vector<std::string> errors_;

    std::vector<std::unordered_map<std::string, Symbol>> scopes_;

    std::unordered_map<std::string, FunctionInfo> functions_;
    std::unordered_map<std::string, FormulaInfo> formulas_;

private:
    void report(const std::string& message, const Node* node = nullptr);

    void collectDeclarations();
    void collectFunction(const FunctionDecl& function);
    void collectFormula(const FormulaDecl& formula);

    void enterScope();
    void leaveScope();

    bool declareVariable(VariableDecl& variable, bool inferable = false);

    bool declareSymbol(const std::string& name,
                       SemanticType type,
                       VariableDecl* declaration = nullptr,
                       bool inferable = false);

    Symbol* lookup(const std::string& name);
    const Symbol* lookup(const std::string& name) const;

    static SemanticType fromDeclaredType(Type type);

    void checkDeclaration(Declaration& declaration);
    void checkFunction(FunctionDecl& function);
    void checkFormula(FormulaDecl& formula);

    bool inferLocalTypes(FunctionDecl& function);
    bool inferStatement(const Statement* statement);
    SemanticType inferExpression(const Expression* expression);

    SemanticType checkExpression(Expression* expression);

    SemanticType checkFunctionCall(const FunctionCallExpr& call);

    void
    checkCallArguments(const std::string& name,
                       const std::vector<std::unique_ptr<Expression>>& args,
                       const std::vector<SemanticType>& expectedTypes,
                       const std::string& callableKind,
                       const Node* node = nullptr);

    void checkPredicate(const Predicate* predicate);
    void checkStatement(const Statement* statement);

    void checkUninferredLocals(const FunctionDecl& function);

    void requireType(SemanticType actual,
                     SemanticType expected,
                     const std::string& context,
                     const Node* node = nullptr);

    void collectImplicitLocals(FunctionDecl& function);
    void collectImplicitLocals(const Statement* statement,
                               FunctionDecl& function);
};
