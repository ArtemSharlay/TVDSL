#include "ast/AST.hpp"
#include "ast/Declaration.hpp"
#include "ast/Expression.hpp"
#include "ast/Predicate.hpp"
#include "ast/Statement.hpp"
#include "ir/IR.hpp"
#include <algorithm>
#include <queue>
#include <sstream>
#include <stdexcept>

std::string IROperand::str() const
{
    return text;
}

bool IRInstruction::hasSideEffects() const
{
    return opcode == "store" || opcode == "call" || opcode == "return"
           || opcode == "print" || opcode == "assert" || opcode == "assume"
           || opcode == "br" || opcode == "jmp" || opcode == "label";
}

std::string IRInstruction::str() const
{
    std::ostringstream o;
    if (opcode == "label")
        return dst.str() + ":";
    if (opcode == "param")
        return "  param " + dst.str();
    if (opcode == "jmp")
        return "  jmp " + dst.str();
    if (opcode == "br")
        return "  br " + a.str() + ", " + dst.str() + ", " + b.str();
    if (opcode == "return")
        return "  return"
               + (!extra.empty()
                      ? " " + extra
                      : (a.kind == IROperand::Kind::None ? "" : " " + a.str()));
    if (opcode == "call") {
        if (dst.kind != IROperand::Kind::None)
            o << "  " << dst.str() << " = ";
        else
            o << "  ";
        o << "call " << extra;
        return o.str();
    }
    if (opcode == "assert" || opcode == "assume")
        return "  " + opcode + " " + a.str();
    if (opcode == "copy")
        return "  " + dst.str() + " = copy " + a.str();
    if (opcode == "const")
        return "  " + dst.str() + " = const " + a.str();
    if (opcode == "neg")
        return "  " + dst.str() + " = -" + a.str();
    if (opcode == "load")
        return "  " + dst.str() + " = " + "load " + a.str() + " " + b.str();
    if (opcode == "store")
        return "  " + dst.str() + " = " + "store " + dst.str() + " " + a.str()
               + " " + b.str();

    return "  " + dst.str() + " = " + a.str() + " " + opcode + " " + b.str();
}

std::string IRProgram::toString() const
{
    std::ostringstream o;
    for (auto const& i : instructions)
        o << i.str() << '\n';
    return o.str();
}

static std::string escapeJson(const std::string& value)
{
    std::ostringstream out;

    for (unsigned char c : value) {
        switch (c) {
        case '"':
            out << "\\\"";
            break;
        case '\\':
            out << "\\\\";
            break;
        case '\n':
            out << "\\n";
            break;
        case '\r':
            out << "\\r";
            break;
        case '\t':
            out << "\\t";
            break;
        case '\b':
            out << "\\b";
            break;
        case '\f':
            out << "\\f";
            break;
        default:
            if (c < 0x20) {
                const char hex[] = "0123456789abcdef";
                out << "\\u00" << hex[c >> 4] << hex[c & 0x0f];
            }
            else {
                out << static_cast<char>(c);
            }
        }
    }

    return out.str();
}

std::string IRProgram::toJson() const
{
    std::ostringstream o;

    o << "{\n";
    o << "  \"instructions\": [\n";

    for (size_t i = 0; i < instructions.size(); ++i) {
        const auto& x = instructions[i];

        o << "    {\n";
        o << "      \"op\": \"" << escapeJson(x.opcode) << "\",\n";
        o << "      \"dst\": \"" << escapeJson(x.dst.str()) << "\",\n";
        o << "      \"a\": \"" << escapeJson(x.a.str()) << "\",\n";
        o << "      \"b\": \"" << escapeJson(x.b.str()) << "\",\n";
        o << "      \"extra\": \"" << escapeJson(x.extra) << "\"\n";
        o << "    }";

        if (i + 1 < instructions.size())
            o << ",";

        o << "\n";
    }

    o << "  ]\n";
    o << "}\n";

    return o.str();
}

void IRGenerator::emit(std::string op,
                       IROperand d,
                       IROperand a,
                       IROperand b,
                       std::string x,
                       const Node* n)
{
    IRInstruction i;
    i.opcode = std::move(op);
    i.dst = std::move(d);
    i.a = std::move(a);
    i.b = std::move(b);
    i.extra = std::move(x);

    program_.instructions.push_back(std::move(i));
}

std::string IRGenerator::temp()
{
    return "%t" + std::to_string(nextTemp_++);
}

std::string IRGenerator::label()
{
    return "L" + std::to_string(nextLabel_++);
}

IROperand IRGenerator::expression(const Expression* e)
{
    if (!e)
        return { };
    if (auto* n = dynamic_cast<const NumberExpr*>(e))
        return IROperand::imm(n->value);
    if (auto* v = dynamic_cast<const VariableExpr*>(e))
        return IROperand::var(v->name);
    if (auto* b = dynamic_cast<const BoolLiteralExpr*>(e))
        return IROperand::imm(b->value ? 1 : 0);
    if (auto* u = dynamic_cast<const UnaryExpr*>(e)) {
        auto a = expression(u->operand.get());
        auto t = IROperand::temp(temp());
        emit("neg", t, a, { }, { }, e);
        return t;
    }
    if (auto* b = dynamic_cast<const BinaryExpr*>(e)) {
        auto a = expression(b->left.get()), c = expression(b->right.get());
        auto t = IROperand::temp(temp());
        emit(b->op, t, a, c, { }, e);
        return t;
    }
    if (auto* a = dynamic_cast<const ArrayAccessExpr*>(e)) {
        auto ix = expression(a->index.get());
        auto t = IROperand::temp(temp());
        emit("load", t, IROperand::var(a->name), ix, { }, e);
        return t;
    }
    if (auto* c = dynamic_cast<const FunctionCallExpr*>(e)) {
        std::string args;
        for (size_t i = 0; i < c->args.size(); ++i) {
            if (i)
                args += ", ";
            args += expression(c->args[i].get()).str();
        }
        auto t = IROperand::temp(temp());
        emit("call", t, { }, { }, c->name + "(" + args + ")", e);
        return t;
    }
    return { };
}

IROperand IRGenerator::predicate(const Predicate* p)
{
    if (!p)
        return IROperand::imm(1);
    if (auto* b = dynamic_cast<const BoolPredicate*>(p))
        return IROperand::imm(b->value ? 1 : 0);
    if (auto* c = dynamic_cast<const ComparisonPredicate*>(p)) {
        auto t = IROperand::temp(temp());
        emit(compareOpToString(c->op),
             t,
             expression(c->left.get()),
             expression(c->right.get()),
             { },
             p);
        return t;
    }
    if (auto* l = dynamic_cast<const LogicalPredicate*>(p)) {
        auto t = IROperand::temp(temp());
        emit(l->op == LogicalOp::And ? "and" : "or",
             t,
             predicate(l->left.get()),
             predicate(l->right.get()),
             { },
             p);
        return t;
    }
    if (auto* n = dynamic_cast<const NotPredicate*>(p)) {
        auto t = IROperand::temp(temp());
        emit("==", t, predicate(n->operand.get()), IROperand::imm(0), { }, p);
        return t;
    }
    if (auto* i = dynamic_cast<const ImplicationPredicate*>(p)) {
        auto t = IROperand::temp(temp());
        emit("implies",
             t,
             predicate(i->left.get()),
             predicate(i->right.get()),
             { },
             p);
        return t;
    }
    if (auto* c = dynamic_cast<const FormulaCallPredicate*>(p)) {
        std::string args;
        for (size_t i = 0; i < c->args.size(); ++i) {
            if (i)
                args += ", ";
            args += expression(c->args[i].get()).str();
        }
        auto t = IROperand::temp(temp());
        emit("call", t, { }, { }, c->name + "(" + args + ")", p);
        return t;
    }
    return IROperand::imm(1);
}

void IRGenerator::statement(const Statement* s)
{
    if (!s)
        return;
    if (auto* a = dynamic_cast<const AssignmentStmt*>(s)) {
        emit("copy",
             IROperand::var(a->target),
             expression(a->value.get()),
             { },
             { },
             s);
        return;
    }
    if (auto* a = dynamic_cast<const ArrayAssignmentStmt*>(s)) {
        emit("store",
             IROperand::var(a->arrayName),
             expression(a->index.get()),
             expression(a->value.get()),
             { },
             s);
        return;
    }
    if (auto* t = dynamic_cast<const TupleAssignmentStmt*>(s)) {
        std::string args;
        for (size_t i = 0; i < t->call->args.size(); ++i) {
            if (i)
                args += ", ";
            args += expression(t->call->args[i].get()).str();
        }
        for (size_t i = 0; i < t->targets.size(); ++i) {
            auto v = IROperand::temp(temp());
            emit("call",
                 v,
                 { },
                 { },
                 t->call->name + "(" + args + ") -> result#"
                     + std::to_string(i),
                 s);
            emit("copy", IROperand::var(t->targets[i]), v, { }, { }, s);
        }
        return;
    }
    if (auto* b = dynamic_cast<const BlockStmt*>(s)) {
        for (auto& x : b->body)
            statement(x.get());
        return;
    }
    if (auto* i = dynamic_cast<const IfStmt*>(s)) {
        auto yes = label(), no = label(), end = label();
        emit("br",
             IROperand::label(yes),
             predicate(i->condition.get()),
             IROperand::label(no),
             { },
             s);
        emit("label", IROperand::label(yes));
        statement(i->thenBranch.get());
        emit("jmp", IROperand::label(end));
        emit("label", IROperand::label(no));
        statement(i->elseBranch.get());
        emit("label", IROperand::label(end));
        return;
    }
    if (auto* w = dynamic_cast<const WhileStmt*>(s)) {
        auto head = label(), body = label(), end = label();
        emit("label", IROperand::label(head));
        auto c = predicate(w->condition.get());
        emit("br", IROperand::label(body), c, IROperand::label(end), { }, s);
        emit("label", IROperand::label(body));
        if (w->invariant)
            emit("assert",
                 { },
                 predicate(w->invariant.get()),
                 { },
                 "loop invariant",
                 s);
        statement(w->body.get());
        emit("jmp", IROperand::label(head));
        emit("label", IROperand::label(end));
        return;
    }
    if (auto* a = dynamic_cast<const AssertStmt*>(s)) {
        emit("assert", { }, predicate(a->predicate.get()), { }, { }, s);
        return;
    }
    if (auto* a = dynamic_cast<const AssumeStmt*>(s)) {
        emit("assume", { }, predicate(a->predicate.get()), { }, { }, s);
        return;
    }
}

void IRGenerator::function(const FunctionDecl& f)
{
    emit("label", IROperand::label("func_" + f.name));
    for (auto& p : f.parameters)
        emit("param", IROperand::var(p->name));
    statement(f.body.get());
    if (!program_.instructions.empty()
        && program_.instructions.back().opcode != "return")
    {
        std::string values;
        for (size_t i = 0; i < f.returns.size(); ++i) {
            if (i)
                values += ", ";
            values += f.returns[i]->name;
        }
        emit("return", { }, { }, { }, values);
    }
}
IRProgram IRGenerator::generate(const Module& m)
{
    program_ = IRProgram { };
    nextTemp_ = nextLabel_ = 0;
    for (auto& d : m.declarations)
        if (auto* f = dynamic_cast<const FunctionDecl*>(d.get())) {
            function(*f);
        }
    return program_;
}

static bool isTerm(const IRInstruction& i)
{
    return i.opcode == "jmp" || i.opcode == "br" || i.opcode == "return";
}

void IRProgram::buildCFG()
{
    cfg.blocks.clear();
    std::vector<size_t> starts { 0 };
    std::unordered_map<std::string, size_t> labels;
    for (size_t i = 0; i < instructions.size(); ++i) {
        if (instructions[i].opcode == "label") {
            if (i) {
                starts.push_back(i);
            } //
            labels[instructions[i].dst.str()] = i;
        }
        if (isTerm(instructions[i]) && i + 1 < instructions.size())
            starts.push_back(i + 1);
    }
    std::sort(starts.begin(), starts.end());
    starts.erase(std::unique(starts.begin(), starts.end()), starts.end());
    for (size_t b = 0; b < starts.size(); ++b) {
        BasicBlock bb;
        bb.id = (int)b;
        size_t end =
            b + 1 < starts.size() ? starts[b + 1] : instructions.size();
        for (size_t i = starts[b]; i < end; ++i)
            bb.instructions.push_back(instructions[i]);
        cfg.blocks.push_back(std::move(bb));
    }
    std::unordered_map<std::string, int> labelBlock;
    for (auto& b : cfg.blocks)
        for (auto& i : b.instructions)
            if (i.opcode == "label")
                labelBlock[i.dst.str()] = b.id;
    for (size_t k = 0; k < cfg.blocks.size(); ++k) {
        auto& b = cfg.blocks[k];
        if (b.instructions.empty())
            continue;
        auto& last = b.instructions.back();
        auto add = [&](std::string l) {
            auto it = labelBlock.find(l);
            if (it != labelBlock.end()
                && std::find(
                       b.successors.begin(), b.successors.end(), it->second)
                       == b.successors.end())
                b.successors.push_back(it->second);
        };
        if (last.opcode == "jmp")
            add(last.dst.str());
        else if (last.opcode == "br") {
            add(last.dst.str());
            add(last.b.str());
        }
        else if (last.opcode != "return" && k + 1 < cfg.blocks.size())
            b.successors.push_back((int)k + 1);
    }
    for (auto& b : cfg.blocks)
        for (int s : b.successors)
            cfg.blocks[s].predecessors.push_back(b.id);
}

static void operands(const IRInstruction& instruction,
                     std::vector<std::string>& uses,
                     std::vector<std::string>& defs)
{
    uses.clear();
    defs.clear();

    auto addUse = [&](const IROperand& operand) {
        if (operand.kind == IROperand::Kind::Variable
            || operand.kind == IROperand::Kind::Temporary)
        {
            uses.push_back(operand.text);
        }
    };

    auto addDef = [&](const IROperand& operand) {
        if (operand.kind == IROperand::Kind::Variable
            || operand.kind == IROperand::Kind::Temporary)
        {
            defs.push_back(operand.text);
        }
    };


    auto addUsesFromExtra = [&](const std::string& extra) {
        std::string name;

        auto flush = [&]() {
            if (!name.empty()) {
                uses.push_back(name);
                name.clear();
            }
        };

        for (char c : extra) {
            if (std::isalnum(static_cast<unsigned char>(c)) || c == '_'
                || c == '%')
            {
                name += c;
            }
            else {
                flush();
            }
        }

        flush();
    };


    if (instruction.opcode == "copy" || instruction.opcode == "neg"
        || instruction.opcode == "load")
    {
        addUse(instruction.a);
    }
    else if (instruction.opcode == "add" || instruction.opcode == "sub"
             || instruction.opcode == "mul" || instruction.opcode == "div"
             || instruction.opcode == "+" || instruction.opcode == "-"
             || instruction.opcode == "*" || instruction.opcode == "/")
    {
        addUse(instruction.a);
        addUse(instruction.b);
    }
    else if (instruction.opcode == "store") {
        addUse(instruction.a);
        addUse(instruction.b);
    }
    else if (instruction.opcode == "return") {
        addUse(instruction.a);
        addUse(instruction.b);

        addUsesFromExtra(instruction.extra);
    }
    else if (instruction.opcode == "br" || instruction.opcode == "assert"
             || instruction.opcode == "assume" || instruction.opcode == "print")
    {
        addUse(instruction.a);
        addUse(instruction.b);
    }
    else if (instruction.opcode == "call") {
        addUse(instruction.a);
        addUse(instruction.b);

        addUsesFromExtra(instruction.extra);
    }

    addDef(instruction.dst);
}


void ControlFlowGraph::computeLiveness()
{
    for (auto& b : blocks) {
        b.use.clear();
        b.def.clear();
        b.liveIn.clear();
        b.liveOut.clear();

        for (const auto& i : b.instructions) {
            std::vector<std::string> uses;
            std::vector<std::string> defs;

            operands(i, uses, defs);

            for (const auto& x : uses) {
                if (!b.def.count(x))
                    b.use.insert(x);
            }

            for (const auto& x : defs)
                b.def.insert(x);
        }
    }

    bool change = true;

    while (change) {
        change = false;

        for (auto it = blocks.rbegin(); it != blocks.rend(); ++it) {
            auto& b = *it;

            auto oldOut = b.liveOut;
            auto oldIn = b.liveIn;

            b.liveOut.clear();

            for (int s : b.successors) {
                b.liveOut.insert(blocks[s].liveIn.begin(),
                                 blocks[s].liveIn.end());
            }

            b.liveIn = b.use;

            for (const auto& x : b.liveOut) {
                if (!b.def.count(x))
                    b.liveIn.insert(x);
            }

            if (oldIn != b.liveIn || oldOut != b.liveOut)
                change = true;
        }
    }
}
std::map<std::string, std::set<std::string>>
ControlFlowGraph::interferenceGraph() const
{
    std::map<std::string, std::set<std::string>> g;

    for (const auto& b : blocks) {
        auto live = b.liveOut;

        for (auto it = b.instructions.rbegin(); it != b.instructions.rend();
             ++it)
        {
            const auto& i = *it;

            std::vector<std::string> uses;
            std::vector<std::string> defs;


            operands(i, uses, defs);

            for (const auto& d : defs) {
                if (d.rfind("%t", 0) != 0)
                    continue;
                g[d];

                for (const auto& x : live) {
                    if (x != d && x.rfind("%t", 0) == 0) {
                        g[d].insert(x);
                        g[x].insert(d);
                    }
                }

                live.erase(d);
            }

            for (const auto& x : uses) {
                if (x.rfind("%t", 0) == 0)
                    live.insert(x);
            }
        }
    }

    return g;
}

std::map<std::string, int> ControlFlowGraph::colorTemporaries() const
{
    auto g = interferenceGraph();
    std::vector<std::pair<std::string, size_t>> v;
    for (auto& x : g)
        v.push_back({ x.first, x.second.size() });
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) {
        return a.second > b.second;
    });
    std::map<std::string, int> c;
    for (auto& x : v) {
        std::set<int> used;
        for (auto& n : g[x.first])
            if (c.count(n))
                used.insert(c[n]);
        int k = 0;
        while (used.count(k))
            ++k;
        c[x.first] = k;
    }
    return c;
}

std::string ControlFlowGraph::toDot() const
{
    std::ostringstream o;

    o << "digraph CFG {\n";

    for (const auto& b : blocks) {
        o << "    B" << b.id << " [shape=box,label=\"B" << b.id;

        for (const auto& instruction : b.instructions) {
            std::string s = instruction.str();

            std::string escaped;

            for (char c : s) {
                if (c == '\\')
                    escaped += "\\\\";
                else if (c == '"')
                    escaped += "\\\"";
                else if (c == '\n')
                    escaped += "\\n";
                else
                    escaped += c;
            }

            o << "\\n" << escaped;
        }

        o << "\"];\n";

        for (int successor : b.successors) {
            o << "    B" << b.id << " -> B" << successor << ";\n";
        }
    }

    o << "}\n";

    return o.str();
}

void IRProgram::optimize(const OptimizationOptions& o)
{

if (o.constantPropagation) {
        buildCFG();

        for (auto& bb : cfg.blocks) {
            std::unordered_map<std::string, long long> constants;

            for (auto& i : bb.instructions) {

                auto substitute = [&](IROperand& x) {
                    if (x.kind == IROperand::Kind::Variable
                        || x.kind == IROperand::Kind::Temporary)
                    {

                        auto it = constants.find(x.text);

                        if (it != constants.end())
                            x = IROperand::imm(it->second);
                    }
                };

                substitute(i.a);
                substitute(i.b);

                if (i.opcode == "const") {
                    if (i.a.isConstant()) {
                        constants[i.dst.text] = i.a.constant();
                    }
                    else {
                        constants.erase(i.dst.text);
                    }
                }

                else if (i.opcode == "copy") {
                    if (i.a.isConstant()) {
                        constants[i.dst.text] = i.a.constant();
                    }
                    else {
                        constants.erase(i.dst.text);
                    }
                }

                else if (i.opcode == "+" || i.opcode == "-" || i.opcode == "*"
                         || i.opcode == "/")
                {

                    if (i.a.isConstant() && i.b.isConstant()) {
                        long long x = i.a.constant();
                        long long y = i.b.constant();

                        if (i.opcode != "/" || y != 0) {
                            long long result = 0;

                            if (i.opcode == "+")
                                result = x + y;
                            else if (i.opcode == "-")
                                result = x - y;
                            else if (i.opcode == "*")
                                result = x * y;
                            else
                                result = x / y;

                            i.opcode = "const";
                            i.a = IROperand::imm(result);
                            i.b = {};

                            constants[i.dst.text] = result;
                        }
                        else {
                            constants.erase(i.dst.text);
                        }
                    }
                    else {
                        constants.erase(i.dst.text);
                    }
                }

                else if (i.dst.kind != IROperand::Kind::None) {
                    constants.erase(i.dst.text);
                }
            }
        }

        instructions.clear();

        for (auto& b : cfg.blocks) {
            for (auto& i : b.instructions)
                instructions.push_back(i);
        }
    }

    if (o.algebraicSimplification) {
        for (auto& i : instructions) {

            if (i.opcode == "+" && i.b.isConstant() && i.b.constant() == 0) {

                i.opcode = "copy";
                i.b = { };
            }
            else if (i.opcode == "+" && i.a.isConstant() && i.a.constant() == 0)
            {

                i.opcode = "copy";
                i.a = i.b;
                i.b = { };
            }
            else if (i.opcode == "*" && i.b.isConstant() && i.b.constant() == 1)
            {

                i.opcode = "copy";
                i.b = { };
            }
            else if (i.opcode == "*" && i.a.isConstant() && i.a.constant() == 1)
            {

                i.opcode = "copy";
                i.a = i.b;
                i.b = { };
            }
            else if (i.opcode == "*"
                     && ((i.a.isConstant() && i.a.constant() == 0)
                         || (i.b.isConstant() && i.b.constant() == 0)))
            {

                i.opcode = "const";
                i.a = IROperand::imm(0);
                i.b = { };
            }
        }
    }

    if (o.commonSubexpressionElimination) {
        buildCFG();

        for (auto& bb : cfg.blocks) {
            std::map<std::string, IROperand> seen;

            for (auto& i : bb.instructions) {

                if (i.opcode == "+" || i.opcode == "-" || i.opcode == "*"
                    || i.opcode == "/")
                {

                    std::string key =
                        i.opcode + "|" + i.a.str() + "|" + i.b.str();

                    auto it = seen.find(key);

                    if (it != seen.end()) {
                        i.opcode = "copy";
                        i.a = it->second;
                        i.b = { };
                    }
                    else {
                        seen[key] = i.dst;
                    }
                }

                if (i.dst.kind == IROperand::Kind::Variable) {
                    for (auto it = seen.begin(); it != seen.end();) {
                        if (it->first.find(i.dst.text) != std::string::npos)
                            it = seen.erase(it);
                        else
                            ++it;
                    }
                }
            }
        }

        instructions.clear();

        for (auto& b : cfg.blocks) {
            for (auto& i : b.instructions)
                instructions.push_back(i);
        }
    }

    if (o.deadCodeElimination) {
        buildCFG();
        cfg.computeLiveness();

        for (auto& bb : cfg.blocks) {
            auto live = bb.liveOut;

            for (auto it = bb.instructions.rbegin();
                 it != bb.instructions.rend();
                 ++it)
            {

                auto& i = *it;

                std::vector<std::string> uses;
                std::vector<std::string> defs;

                operands(i, uses, defs);

                bool dead = !defs.empty() && !i.hasSideEffects();

                for (const auto& d : defs) {
                    if (live.count(d)) {
                        dead = false;
                        break;
                    }
                }

                if (dead) {
                    i.opcode = "nop";
                    continue;
                }

                for (const auto& d : defs)
                    live.erase(d);

                live.insert(uses.begin(), uses.end());
            }
        }

        instructions.clear();

        for (auto& bb : cfg.blocks) {
            for (auto& i : bb.instructions) {
                if (i.opcode != "nop")
                    instructions.push_back(i);
            }
        }
    }

    buildCFG();
}

void IRProgram::buildRegisterAllocation()
{
    buildCFG();

    cfg.computeLiveness();

    registerColors = cfg.colorTemporaries();
}
