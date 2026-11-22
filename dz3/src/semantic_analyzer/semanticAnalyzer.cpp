#include "semantic_analyzer/SemanticAnalyzer.hpp"

#include <algorithm>
#include <iostream>
#include <utility>

SemanticAnalyzer::SemanticAnalyzer(Module& module)
    : module_(module)
{ }

bool SemanticAnalyzer::analyze()
{
    errors_.clear();
    functions_.clear();
    formulas_.clear();
    scopes_.clear();

    collectDeclarations();

    for (auto& declaration : module_.declarations) {
        if (declaration)
            checkDeclaration(*declaration);
    }

    return errors_.empty();
}

const std::vector<std::string>& SemanticAnalyzer::errors() const noexcept
{
    return errors_;
}

void SemanticAnalyzer::printErrors(std::ostream& out) const
{
    for (const auto& error : errors_)
        out << "semantic error at " << error << '\n';
}

void SemanticAnalyzer::report(const std::string& message, const Node* node)
{
    if (node && node->row >= 0 && node->col >= 0) {
        errors_.push_back(std::to_string(node->row) + ":"
                          + std::to_string(node->col) + ": " + message);
    }
    else {
        errors_.push_back("?:?: " + message);
    }
}

SemanticType SemanticAnalyzer::fromDeclaredType(Type type)
{
    switch (type) {
    case Type::Unknown:
        return SemanticType::Unknown;

    case Type::Int:
        return SemanticType::Int;

    case Type::IntArray:
        return SemanticType::IntArray;
    }

    return SemanticType::Error;
}

void SemanticAnalyzer::collectDeclarations()
{
    for (const auto& declaration : module_.declarations) {
        if (!declaration)
            continue;

        if (const auto* function =
                dynamic_cast<const FunctionDecl*>(declaration.get()))
        {
            collectFunction(*function);
        }
        else if (const auto* formula =
                     dynamic_cast<const FormulaDecl*>(declaration.get()))
        {
            collectFormula(*formula);
        }
        else if (dynamic_cast<const VariableDecl*>(declaration.get())) {
            report("variable cannot be declared at module level",
                   declaration.get());
        }
        else {
            report("unknown declaration type at module level",
                   declaration.get());
        }
    }
}

void SemanticAnalyzer::collectFunction(const FunctionDecl& function)
{
    if (function.name == "length") {
        report("name 'length' is reserved for built-in function", &function);
        return;
    }

    if (functions_.count(function.name) || formulas_.count(function.name)) {
        report("redeclaration of a function or formula '" + function.name + "'",
               &function);
        return;
    }

    FunctionInfo info;

    for (const auto& parameter : function.parameters) {
        if (parameter)
            info.parameterTypes.push_back(fromDeclaredType(parameter->type));
    }

    for (const auto& result : function.returns) {
        if (result)
            info.returnTypes.push_back(fromDeclaredType(result->type));
    }

    functions_.emplace(function.name, std::move(info));
}

void SemanticAnalyzer::collectFormula(const FormulaDecl& formula)
{
    if (functions_.count(formula.name) || formulas_.count(formula.name)) {
        report("redeclaration of a function or formula '" + formula.name + "'",
               &formula);
        return;
    }

    FormulaInfo info;

    for (const auto& parameter : formula.parameters) {
        if (parameter)
            info.parameterTypes.push_back(fromDeclaredType(parameter->type));
    }

    formulas_.emplace(formula.name, std::move(info));
}

void SemanticAnalyzer::enterScope()
{
    scopes_.emplace_back();
}

void SemanticAnalyzer::leaveScope()
{
    if (!scopes_.empty())
        scopes_.pop_back();
}

bool SemanticAnalyzer::declareSymbol(const std::string& name,
                                     SemanticType type,
                                     VariableDecl* declaration,
                                     bool inferable)
{
    if (scopes_.empty())
        enterScope();

    auto& scope = scopes_.back();

    if (scope.count(name)) {
        report("redeclaration of variable '" + name + "' in the same scope",
               declaration);
        return false;
    }

    scope.emplace(name, Symbol { type, declaration, inferable });

    return true;
}

bool SemanticAnalyzer::declareVariable(VariableDecl& variable, bool inferable)
{
    return declareSymbol(
        variable.name, fromDeclaredType(variable.type), &variable, inferable);
}

SemanticAnalyzer::Symbol* SemanticAnalyzer::lookup(const std::string& name)
{
    for (auto scope = scopes_.rbegin(); scope != scopes_.rend(); ++scope) {
        auto it = scope->find(name);

        if (it != scope->end())
            return &it->second;
    }

    return nullptr;
}

const SemanticAnalyzer::Symbol*
SemanticAnalyzer::lookup(const std::string& name) const
{
    for (auto scope = scopes_.rbegin(); scope != scopes_.rend(); ++scope) {
        auto it = scope->find(name);

        if (it != scope->end())
            return &it->second;
    }

    return nullptr;
}

void SemanticAnalyzer::checkDeclaration(Declaration& declaration)
{
    if (auto* function = dynamic_cast<FunctionDecl*>(&declaration)) {
        checkFunction(*function);
        return;
    }

    if (auto* formula = dynamic_cast<FormulaDecl*>(&declaration)) {
        checkFormula(*formula);
        return;
    }
}

void SemanticAnalyzer::checkFunction(FunctionDecl& function)
{
    collectImplicitLocals(function);

    enterScope();

    for (auto& parameter : function.parameters) {
        if (!parameter)
            continue;

        if (parameter->type == Type::Unknown) {
            report("parameter '" + parameter->name
                       + "' must have an explicit type",
                   parameter.get());
        }

        declareVariable(*parameter);
    }

    for (auto& result : function.returns) {
        if (!result)
            continue;

        if (result->type == Type::Unknown) {
            report("return variable '" + result->name
                       + "' must have an explicit type",
                   result.get());
        }

        declareVariable(*result);
    }

    for (auto& local : function.locals) {
        if (!local)
            continue;

        declareVariable(*local, local->type == Type::Unknown);
    }

    inferLocalTypes(function);

    checkUninferredLocals(function);

    if (function.requiresPredicate)
        checkPredicate(function.requiresPredicate.get());

    if (function.ensures)
        checkPredicate(function.ensures.get());

    if (function.body)
        checkStatement(function.body.get());

    leaveScope();
}

void SemanticAnalyzer::checkFormula(FormulaDecl& formula)
{
    enterScope();

    for (auto& parameter : formula.parameters) {
        if (!parameter)
            continue;

        if (parameter->type == Type::Unknown) {
            report("formula parameter '" + parameter->name
                       + "' must have an explicit type",
                   parameter.get());
        }

        declareVariable(*parameter);
    }

    if (formula.body)
        checkPredicate(formula.body.get());

    leaveScope();
}

bool SemanticAnalyzer::inferLocalTypes(FunctionDecl& function)
{
    if (!function.body)
        return false;

    bool anyChange = false;

    const std::size_t maxPasses = function.locals.size() + 1;

    for (std::size_t pass = 0; pass < maxPasses; ++pass) {
        bool changed = inferStatement(function.body.get());

        anyChange = anyChange || changed;

        if (!changed)
            break;
    }

    return anyChange;
}

SemanticType SemanticAnalyzer::inferExpression(const Expression* expression)
{
    if (!expression)
        return SemanticType::Error;

    if (dynamic_cast<const NumberExpr*>(expression))
        return SemanticType::Int;

    if (dynamic_cast<const BoolLiteralExpr*>(expression))
        return SemanticType::Bool;

    if (const auto* variable = dynamic_cast<const VariableExpr*>(expression)) {
        const Symbol* symbol = lookup(variable->name);

        if (!symbol)
            return SemanticType::Error;

        return symbol->type;
    }

    if (const auto* binary = dynamic_cast<const BinaryExpr*>(expression)) {
        SemanticType left = inferExpression(binary->left.get());
        SemanticType right = inferExpression(binary->right.get());

        if (left == SemanticType::Unknown || right == SemanticType::Unknown) {
            return SemanticType::Unknown;
        }

        if (left != SemanticType::Int || right != SemanticType::Int) {
            return SemanticType::Error;
        }

        return SemanticType::Int;
    }

    if (const auto* unary = dynamic_cast<const UnaryExpr*>(expression)) {
        SemanticType operand = inferExpression(unary->operand.get());

        if (operand == SemanticType::Unknown)
            return SemanticType::Unknown;

        return operand == SemanticType::Int ? SemanticType::Int
                                            : SemanticType::Error;
    }

    if (const auto* access = dynamic_cast<const ArrayAccessExpr*>(expression)) {
        const Symbol* symbol = lookup(access->name);

        if (!symbol)
            return SemanticType::Error;

        SemanticType index = inferExpression(access->index.get());

        if (symbol->type == SemanticType::Unknown
            || index == SemanticType::Unknown)
        {
            return SemanticType::Unknown;
        }

        if (symbol->type != SemanticType::IntArray
            || index != SemanticType::Int)
        {
            return SemanticType::Error;
        }

        return SemanticType::Int;
    }

    if (const auto* call = dynamic_cast<const FunctionCallExpr*>(expression)) {
        if (call->name == "length") {
            if (call->args.size() != 1)
                return SemanticType::Error;

            SemanticType argument = inferExpression(call->args.front().get());

            if (argument == SemanticType::Unknown)
                return SemanticType::Unknown;

            return argument == SemanticType::IntArray ? SemanticType::Int
                                                      : SemanticType::Error;
        }

        auto it = functions_.find(call->name);

        if (it == functions_.end())
            return SemanticType::Error;

        if (it->second.returnTypes.size() != 1)
            return SemanticType::Error;

        return it->second.returnTypes.front();
    }

    return SemanticType::Error;
}

bool SemanticAnalyzer::inferStatement(const Statement* statement)
{
    if (!statement)
        return false;

    bool changed = false;

    if (const auto* assignment = dynamic_cast<const AssignmentStmt*>(statement))
    {
        Symbol* target = lookup(assignment->target);

        if (!target || !target->inferable
            || target->type != SemanticType::Unknown)
        {
            return false;
        }

        SemanticType valueType = inferExpression(assignment->value.get());

        if (valueType == SemanticType::Int
            || valueType == SemanticType::IntArray)
        {
            target->type = valueType;

            if (target->declaration) {
                target->declaration->type =
                    valueType == SemanticType::Int ? Type::Int : Type::IntArray;

                target->declaration->inferred = true;
            }

            changed = true;
        }

        return changed;
    }

    if (const auto* assignment =
            dynamic_cast<const TupleAssignmentStmt*>(statement))
    {
        if (!assignment->call)
            return false;

        auto function = functions_.find(assignment->call->name);

        if (function == functions_.end())
            return false;

        const auto& returnTypes = function->second.returnTypes;

        const std::size_t count =
            std::min(assignment->targets.size(), returnTypes.size());

        for (std::size_t i = 0; i < count; ++i) {
            Symbol* target = lookup(assignment->targets[i]);

            if (!target || !target->inferable
                || target->type != SemanticType::Unknown)
            {
                continue;
            }

            SemanticType resultType = returnTypes[i];

            if (resultType != SemanticType::Int
                && resultType != SemanticType::IntArray)
            {
                continue;
            }

            target->type = resultType;

            if (target->declaration) {
                target->declaration->type = resultType == SemanticType::Int
                                                ? Type::Int
                                                : Type::IntArray;

                target->declaration->inferred = true;
            }

            changed = true;
        }

        return changed;
    }

    if (const auto* conditional = dynamic_cast<const IfStmt*>(statement)) {
        if (conditional->thenBranch)
            changed |= inferStatement(conditional->thenBranch.get());

        if (conditional->elseBranch)
            changed |= inferStatement(conditional->elseBranch.get());

        return changed;
    }

    if (const auto* loop = dynamic_cast<const WhileStmt*>(statement)) {
        if (loop->body)
            changed |= inferStatement(loop->body.get());

        return changed;
    }

    if (const auto* block = dynamic_cast<const BlockStmt*>(statement)) {
        for (const auto& child : block->body) {
            if (child)
                changed |= inferStatement(child.get());
        }

        return changed;
    }

    return false;
}

void SemanticAnalyzer::checkUninferredLocals(const FunctionDecl& function)
{
    for (const auto& local : function.locals) {
        if (!local)
            continue;

        if (local->type == Type::Unknown) {
            report("cannot infer type of local variable '" + local->name + "'",
                   local.get());
        }
    }
}

void SemanticAnalyzer::requireType(SemanticType actual,
                                   SemanticType expected,
                                   const std::string& context,
                                   const Node* node)
{
    if (actual == SemanticType::Error || actual == SemanticType::Unknown
        || expected == SemanticType::Error || expected == SemanticType::Unknown)
    {
        return;
    }

    if (actual != expected) {
        report(context + ": expected type " + semanticTypeName(expected)
                   + ", got " + semanticTypeName(actual),
               node);
    }
}

SemanticType SemanticAnalyzer::checkExpression(Expression* expression)
{
    if (!expression) {
        report("missing expression");
        return SemanticType::Error;
    }

    if (auto* number = dynamic_cast<NumberExpr*>(expression)) {
        number->inferredType = SemanticType::Int;
        return number->inferredType;
    }

    if (auto* boolean = dynamic_cast<BoolLiteralExpr*>(expression)) {
        boolean->inferredType = SemanticType::Bool;
        return boolean->inferredType;
    }

    if (auto* variable = dynamic_cast<VariableExpr*>(expression)) {
        Symbol* symbol = lookup(variable->name);

        if (!symbol) {
            report("use of undeclared variable '" + variable->name + "'",
                   variable);
            variable->inferredType = SemanticType::Error;
            return variable->inferredType;
        }

        variable->inferredType = symbol->type;
        return variable->inferredType;
    }

    if (auto* binary = dynamic_cast<BinaryExpr*>(expression)) {
        SemanticType left = checkExpression(binary->left.get());

        SemanticType right = checkExpression(binary->right.get());

        requireType(left,
                    SemanticType::Int,
                    "left operand of operator '" + binary->op + "'",
                    binary->left.get());

        requireType(right,
                    SemanticType::Int,
                    "right operand of operator '" + binary->op + "'",
                    binary->right.get());

        if (binary->op != "+" && binary->op != "-" && binary->op != "*"
            && binary->op != "/")
        {
            report("unknown arithmetic operator '" + binary->op + "'", binary);
            binary->inferredType = SemanticType::Error;
            return binary->inferredType;
        }

        binary->inferredType =
            (left == SemanticType::Error || right == SemanticType::Error
             || left == SemanticType::Unknown || right == SemanticType::Unknown)
                ? SemanticType::Error
                : SemanticType::Int;

        return binary->inferredType;
    }

    if (auto* unary = dynamic_cast<UnaryExpr*>(expression)) {
        SemanticType operand = checkExpression(unary->operand.get());

        requireType(
            operand, SemanticType::Int, "unary minus", unary->operand.get());

        unary->inferredType = operand == SemanticType::Int
                                  ? SemanticType::Int
                                  : SemanticType::Error;

        return unary->inferredType;
    }

    if (auto* access = dynamic_cast<ArrayAccessExpr*>(expression)) {
        Symbol* symbol = lookup(access->name);

        if (!symbol) {
            report("access to undeclared array '" + access->name + "'", access);
        }
        else {
            requireType(symbol->type,
                        SemanticType::IntArray,
                        "array indexing '" + access->name + "'",
                        access);
        }

        SemanticType index = checkExpression(access->index.get());

        requireType(
            index, SemanticType::Int, "array index", access->index.get());

        access->inferredType = symbol && symbol->type == SemanticType::IntArray
                                       && index == SemanticType::Int
                                   ? SemanticType::Int
                                   : SemanticType::Error;

        return access->inferredType;
    }

    if (auto* call = dynamic_cast<FunctionCallExpr*>(expression)) {
        call->inferredType = checkFunctionCall(*call);
        return call->inferredType;
    }

    report("unknown expression type");
    return SemanticType::Error;
}

SemanticType SemanticAnalyzer::checkFunctionCall(const FunctionCallExpr& call)
{
    if (call.name == "length") {
        if (call.args.size() != 1) {
            report("'length' must have exactly one argument", &call);

            for (const auto& arg : call.args)
                checkExpression(arg.get());

            return SemanticType::Error;
        }

        SemanticType argument = checkExpression(call.args.front().get());

        requireType(argument,
                    SemanticType::IntArray,
                    "argument of built-in function 'length'",
                    call.args.front().get());

        return argument == SemanticType::IntArray ? SemanticType::Int
                                                  : SemanticType::Error;
    }

    auto function = functions_.find(call.name);

    if (function == functions_.end()) {
        if (formulas_.count(call.name)) {
            report("'" + call.name
                       + "' is a formula and cannot be used as an expression",
                   &call);
        }
        else {
            report("call to undeclared function '" + call.name + "'", &call);
        }

        for (const auto& arg : call.args)
            checkExpression(arg.get());

        return SemanticType::Error;
    }

    checkCallArguments(call.name,
                       call.args,
                       function->second.parameterTypes,
                       "functions",
                       &call);

    if (function->second.returnTypes.size() != 1) {
        report("function '" + call.name
                   + "' must return exactly one value in an expression",
               &call);

        return SemanticType::Error;
    }

    return function->second.returnTypes.front();
}

void SemanticAnalyzer::checkCallArguments(
    const std::string& name,
    const std::vector<std::unique_ptr<Expression>>& args,
    const std::vector<SemanticType>& expectedTypes,
    const std::string& callableKind,
    const Node* node)
{
    if (args.size() != expectedTypes.size()) {
        report("incorrect number of arguments in call to " + callableKind + " '"
                   + name + "': expected "
                   + std::to_string(expectedTypes.size()) + ", got "
                   + std::to_string(args.size()),
               node);
    }

    for (std::size_t i = 0; i < args.size(); ++i) {
        SemanticType actual = checkExpression(args[i].get());

        if (i < expectedTypes.size()) {
            requireType(actual,
                        expectedTypes[i],
                        "argument " + std::to_string(i + 1) + " in call '"
                            + name + "'",
                        node);
        }
    }
}

void SemanticAnalyzer::checkPredicate(const Predicate* predicate)
{
    if (!predicate) {
        report("missing predicate");
        return;
    }

    if (dynamic_cast<const BoolPredicate*>(predicate))
        return;

    if (const auto* comparison =
            dynamic_cast<const ComparisonPredicate*>(predicate))
    {
        SemanticType left = checkExpression(comparison->left.get());

        SemanticType right = checkExpression(comparison->right.get());

        requireType(left,
                    SemanticType::Int,
                    "left operand of comparison",
                    comparison->left.get());

        requireType(right,
                    SemanticType::Int,
                    "right operand of comparison",
                    comparison->right.get());

        return;
    }

    if (const auto* logical = dynamic_cast<const LogicalPredicate*>(predicate))
    {
        checkPredicate(logical->left.get());
        checkPredicate(logical->right.get());
        return;
    }

    if (const auto* implication =
            dynamic_cast<const ImplicationPredicate*>(predicate))
    {
        checkPredicate(implication->left.get());
        checkPredicate(implication->right.get());
        return;
    }

    if (const auto* negation = dynamic_cast<const NotPredicate*>(predicate)) {
        checkPredicate(negation->operand.get());
        return;
    }

    if (const auto* quantifier =
            dynamic_cast<const QuantifierPredicate*>(predicate))
    {
        enterScope();

        if (quantifier->variable) {
            if (quantifier->variable->type == Type::Unknown) {
                report("quantifier variable '" + quantifier->variable->name
                           + "' must have an explicit type",
                       quantifier->variable.get());
            }

            declareVariable(*quantifier->variable);
        }
        else {
            report("quantifier is missing variable declaration", quantifier);
        }

        checkPredicate(quantifier->body.get());

        leaveScope();
        return;
    }

    if (const auto* call = dynamic_cast<const FormulaCallPredicate*>(predicate))
    {
        auto formula = formulas_.find(call->name);

        if (formula == formulas_.end()) {
            if (functions_.count(call->name)) {
                report(
                    "'" + call->name
                        + "' is a function and cannot be used as a predicate",
                    call);
            }
            else {
                report("call to undeclared formula '" + call->name + "'", call);
            }

            for (const auto& arg : call->args)
                checkExpression(arg.get());

            return;
        }

        checkCallArguments(call->name,
                           call->args,
                           formula->second.parameterTypes,
                           "formulas",
                           call);

        return;
    }

    report("unknown predicate type", predicate);
}

void SemanticAnalyzer::checkStatement(const Statement* statement)
{
    if (!statement) {
        report("missing statement");
        return;
    }

    if (const auto* assignment = dynamic_cast<const AssignmentStmt*>(statement))
    {
        Symbol* target = lookup(assignment->target);

        if (!target) {
            report("assignment to undeclared variable '" + assignment->target
                       + "'",
                   assignment);
        }

        SemanticType valueType = checkExpression(assignment->value.get());

        if (target) {
            requireType(valueType,
                        target->type,
                        "assignment to variable '" + assignment->target + "'",
                        assignment);
        }

        return;
    }

    if (const auto* assignment =
            dynamic_cast<const ArrayAssignmentStmt*>(statement))
    {
        Symbol* array = lookup(assignment->arrayName);

        if (!array) {
            report("assignment to undeclared array '" + assignment->arrayName
                       + "'",
                   assignment);
        }
        else {
            requireType(array->type,
                        SemanticType::IntArray,
                        "array assignment '" + assignment->arrayName + "'",
                        assignment);
        }

        SemanticType index = checkExpression(assignment->index.get());

        SemanticType value = checkExpression(assignment->value.get());

        requireType(
            index, SemanticType::Int, "array index", assignment->index.get());
        requireType(value,
                    SemanticType::Int,
                    "array element value",
                    assignment->value.get());

        return;
    }

    if (const auto* assignment =
            dynamic_cast<const TupleAssignmentStmt*>(statement))
    {
        if (!assignment->call) {
            report("multiple assignment has no function call", assignment);
            return;
        }

        const auto& call = *assignment->call;

        auto function = functions_.find(call.name);

        if (function == functions_.end()) {
            if (formulas_.count(call.name)) {
                report("'" + call.name + "' is a formula, not a function",
                       &call);
            }
            else {
                report("call to undeclared function '" + call.name + "'",
                       assignment);
            }

            for (const auto& arg : call.args)
                checkExpression(arg.get());

            return;
        }

        checkCallArguments(call.name,
                           call.args,
                           function->second.parameterTypes,
                           "functions",
                           &call);

        const auto& returnTypes = function->second.returnTypes;

        if (assignment->targets.size() != returnTypes.size()) {
            report("number of targets in multiple assignment does not "
                   "match number of function results",
                   assignment);
        }

        const std::size_t count =
            std::min(assignment->targets.size(), returnTypes.size());

        for (std::size_t i = 0; i < assignment->targets.size(); ++i) {
            Symbol* target = lookup(assignment->targets[i]);

            if (!target) {
                report("assignment to undeclared variable '"
                           + assignment->targets[i] + "'",
                       assignment);
                continue;
            }

            if (i < count) {
                requireType(returnTypes[i],
                            target->type,
                            "function result assigned to '"
                                + assignment->targets[i] + "'",
                            assignment);
            }
        }

        return;
    }

    if (const auto* conditional = dynamic_cast<const IfStmt*>(statement)) {
        checkPredicate(conditional->condition.get());

        if (conditional->thenBranch)
            checkStatement(conditional->thenBranch.get());

        if (conditional->elseBranch)
            checkStatement(conditional->elseBranch.get());

        return;
    }

    if (const auto* loop = dynamic_cast<const WhileStmt*>(statement)) {
        checkPredicate(loop->condition.get());

        if (loop->invariant)
            checkPredicate(loop->invariant.get());

        if (loop->body)
            checkStatement(loop->body.get());

        return;
    }

    if (const auto* block = dynamic_cast<const BlockStmt*>(statement)) {
        enterScope();

        for (const auto& child : block->body) {
            if (child)
                checkStatement(child.get());
        }

        leaveScope();
        return;
    }

    if (const auto* assertion = dynamic_cast<const AssertStmt*>(statement)) {
        checkPredicate(assertion->predicate.get());
        return;
    }

    if (const auto* assumption = dynamic_cast<const AssumeStmt*>(statement)) {
        checkPredicate(assumption->predicate.get());
        return;
    }

    report("unknown statement type");
}

void SemanticAnalyzer::collectImplicitLocals(FunctionDecl& function)
{
    if (!function.body)
        return;

    collectImplicitLocals(function.body.get(), function);
}

void SemanticAnalyzer::collectImplicitLocals(const Statement* statement,
                                             FunctionDecl& function)
{
    if (!statement)
        return;

    auto isDeclared = [&](const std::string& name) -> bool {
        for (const auto& parameter : function.parameters) {
            if (parameter && parameter->name == name)
                return true;
        }

        for (const auto& result : function.returns) {
            if (result && result->name == name)
                return true;
        }

        for (const auto& local : function.locals) {
            if (local && local->name == name)
                return true;
        }

        return false;
    };

    auto addImplicitLocal = [&](const std::string& name,
                                const Node* sourceNode) {
        if (isDeclared(name))
            return;

        auto variable = std::make_unique<VariableDecl>();

        variable->name = name;
        variable->type = Type::Unknown;
        variable->inferred = false;
        if (sourceNode) {
            variable->row = sourceNode->row;
            variable->col = sourceNode->col;
        }

        function.locals.push_back(std::move(variable));
    };

    if (const auto* assignment = dynamic_cast<const AssignmentStmt*>(statement))
    {
        addImplicitLocal(assignment->target, assignment);
        return;
    }

    if (const auto* assignment =
            dynamic_cast<const ArrayAssignmentStmt*>(statement))
    {
        addImplicitLocal(assignment->arrayName, assignment);
        return;
    }

    if (const auto* assignment =
            dynamic_cast<const TupleAssignmentStmt*>(statement))
    {
        for (const auto& target : assignment->targets)
            addImplicitLocal(target, assignment);

        return;
    }

    if (const auto* block = dynamic_cast<const BlockStmt*>(statement)) {
        for (const auto& child : block->body) {
            collectImplicitLocals(child.get(), function);
        }

        return;
    }

    if (const auto* conditional = dynamic_cast<const IfStmt*>(statement)) {
        collectImplicitLocals(conditional->thenBranch.get(), function);

        collectImplicitLocals(conditional->elseBranch.get(), function);

        return;
    }

    if (const auto* loop = dynamic_cast<const WhileStmt*>(statement)) {
        collectImplicitLocals(loop->body.get(), function);
        return;
    }
}
