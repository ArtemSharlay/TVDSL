#include "jvm/JasminGenerator.hpp"
#include "ast/AST.hpp"
#include "ast/Expression.hpp"
#include "ast/Predicate.hpp"
#include "ast/Statement.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

namespace
{
std::string descriptor(Type t)
{
    switch (t) {
    case Type::Int:
        return "I";
    case Type::IntArray:
        return "LImmutableIntArray;";
    case Type::Unknown:
        break;
    }
    throw std::runtime_error("Jasmin: unresolved type in method descriptor");
}

struct Signature
{
    std::string args;
    std::string result;
    std::size_t returns = 0;
};

class MethodEmitter
{
public:
    MethodEmitter(const FunctionDecl& fn,
                  const std::unordered_map<std::string, Signature>& signatures,
                  const std::string& owner,
                  bool runtimeAsserts)
        : fn_(fn)
        , signatures_(signatures)
        , owner_(owner)
        , runtimeAsserts_(runtimeAsserts)
    {
        for (const auto& p : fn_.parameters)
            addLocal(p->name, p->type);
        for (const auto& v : fn_.locals)
            addLocal(v->name, v->type);
        for (const auto& v : fn_.returns)
            addLocal(v->name, v->type);
    }

    std::string emit()
    {
        std::ostringstream out;
        out << ".method public static " << fn_.name << methodDescriptor()
            << "\n";
        out << "  .limit stack 128\n";
        out << "  .limit locals 256\n";

        for (const auto& v : fn_.locals) {
            if (v->type == Type::IntArray) {
                out << "  iconst_0\n  newarray int\n"
                    << "  invokestatic "
                       "ImmutableIntArray/of([I)LImmutableIntArray;\n"
                    << "  astore " << slot(v->name) << "\n";
            }
        }
        for (const auto& v : fn_.returns) {
            if (v->type == Type::IntArray) {
                out << "  iconst_0\n  newarray int\n"
                    << "  invokestatic "
                       "ImmutableIntArray/of([I)LImmutableIntArray;\n"
                    << "  astore " << slot(v->name) << "\n";
            }
        }

        if (fn_.body)
            statement(fn_.body.get(), out);
        emitReturn(out);
        out << ".end method\n\n";
        return out.str();
    }

private:
    const FunctionDecl& fn_;
    const std::unordered_map<std::string, Signature>& signatures_;
    const std::string& owner_;
    std::unordered_map<std::string, int> slots_;
    std::unordered_map<std::string, Type> types_;
    int nextLocal_ = 0;
    int labelId_ = 0;
    bool runtimeAsserts_ = false;

    void addLocal(const std::string& name, Type type)
    {
        if (slots_.count(name))
            return;
        slots_[name] = nextLocal_++;
        types_[name] = type;
    }
    int slot(const std::string& name) const
    {
        auto it = slots_.find(name);
        if (it == slots_.end())
            throw std::runtime_error("Jasmin: unknown local '" + name + "'");
        return it->second;
    }
    Type typeOf(const std::string& name) const
    {
        auto it = types_.find(name);
        if (it == types_.end())
            throw std::runtime_error("Jasmin: unknown variable '" + name + "'");
        return it->second;
    }
    std::string methodDescriptor() const
    {
        std::string d = "(";
        for (const auto& p : fn_.parameters)
            d += descriptor(p->type);
        d += ")";
        if (fn_.returns.empty())
            return d + "V";
        if (fn_.returns.size() > 1)
            return d + "[I";
        return d + descriptor(fn_.returns.front()->type);
    }
    std::string label(const char* prefix)
    {
        return std::string(prefix) + "_" + std::to_string(++labelId_);
    }
    static void load(std::ostream& out, Type t, int s)
    {
        out << "  " << (t == Type::Int ? "iload " : "aload ") << s << "\n";
    }
    static void store(std::ostream& out, Type t, int s)
    {
        out << "  " << (t == Type::Int ? "istore " : "astore ") << s << "\n";
    }

    void expression(const Expression* e, std::ostream& out)
    {
        if (!e)
            throw std::runtime_error("Jasmin: null expression");
        if (auto* n = dynamic_cast<const NumberExpr*>(e)) {
            out << "  ldc " << n->value << "\n";
            return;
        }
        if (auto* b = dynamic_cast<const BoolLiteralExpr*>(e)) {
            out << (b->value ? "  iconst_1\n" : "  iconst_0\n");
            return;
        }
        if (auto* v = dynamic_cast<const VariableExpr*>(e)) {
            load(out, typeOf(v->name), slot(v->name));
            return;
        }
        if (auto* b = dynamic_cast<const BinaryExpr*>(e)) {
            expression(b->left.get(), out);
            expression(b->right.get(), out);
            if (b->op == "+")
                out << "  iadd\n";
            else if (b->op == "-")
                out << "  isub\n";
            else if (b->op == "*")
                out << "  imul\n";
            else if (b->op == "/")
                out << "  idiv\n";
            else
                throw std::runtime_error("Jasmin: unsupported binary operator "
                                         + b->op);
            return;
        }
        if (auto* u = dynamic_cast<const UnaryExpr*>(e)) {
            expression(u->operand.get(), out);
            out << "  ineg\n";
            return;
        }
        if (auto* a = dynamic_cast<const ArrayAccessExpr*>(e)) {
            load(out, Type::IntArray, slot(a->name));
            expression(a->index.get(), out);
            out << "  invokevirtual ImmutableIntArray/get(I)I\n";
            return;
        }
        if (auto* u = dynamic_cast<const ArrayAssignmentStmt*>(e)) {
            load(out, Type::IntArray, slot(u->arrayName));
            expression(u->index.get(), out);
            expression(u->value.get(), out);
            out << "  invokevirtual "
                   "ImmutableIntArray/with(II)LImmutableIntArray;\n";
            return;
        }
        if (auto* c = dynamic_cast<const FunctionCallExpr*>(e)) {
            if (c->name == "length") {
                if (c->args.size() != 1)
                    throw std::runtime_error("length expects one argument");
                expression(c->args[0].get(), out);
                out << "  invokevirtual ImmutableIntArray/length()I\n";
                return;
            }
            auto it = signatures_.find(c->name);
            if (it == signatures_.end())
                throw std::runtime_error("Jasmin: unknown function " + c->name);
            for (const auto& a : c->args)
                expression(a.get(), out);
            out << "  invokestatic " << owner_ << "/" << c->name
                << it->second.args << it->second.result << "\n";
            return;
        }
        throw std::runtime_error("Jasmin: unsupported expression node");
    }

    void branch(const Predicate* p,
                const std::string& yes,
                const std::string& no,
                std::ostream& out)
    {
        if (!p)
            throw std::runtime_error("Jasmin: null predicate");
        if (auto* b = dynamic_cast<const BoolPredicate*>(p)) {
            out << "  goto " << (b->value ? yes : no) << "\n";
            return;
        }
        if (auto* n = dynamic_cast<const NotPredicate*>(p)) {
            branch(n->operand.get(), no, yes, out);
            return;
        }
        if (auto* l = dynamic_cast<const LogicalPredicate*>(p)) {
            if (l->op == LogicalOp::And) {
                std::string mid = label("and_rhs");
                branch(l->left.get(), mid, no, out);
                out << mid << ":\n";
                branch(l->right.get(), yes, no, out);
            }
            else {
                std::string mid = label("or_rhs");
                branch(l->left.get(), yes, mid, out);
                out << mid << ":\n";
                branch(l->right.get(), yes, no, out);
            }
            return;
        }
        if (auto* i = dynamic_cast<const ImplicationPredicate*>(p)) {
            std::string mid = label("impl_rhs");
            branch(i->left.get(), mid, yes, out);
            out << mid << ":\n";
            branch(i->right.get(), yes, no, out);
            return;
        }
        if (auto* c = dynamic_cast<const ComparisonPredicate*>(p)) {
            expression(c->left.get(), out);
            expression(c->right.get(), out);
            const char* op = "if_icmpeq";
            switch (c->op) {
            case CompareOp::Equal:
                op = "if_icmpeq";
                break;
            case CompareOp::NotEqual:
                op = "if_icmpne";
                break;
            case CompareOp::Greater:
                op = "if_icmpgt";
                break;
            case CompareOp::Less:
                op = "if_icmplt";
                break;
            case CompareOp::GreaterEqual:
                op = "if_icmpge";
                break;
            case CompareOp::LessEqual:
                op = "if_icmple";
                break;
            }
            out << "  " << op << " " << yes << "\n  goto " << no << "\n";
            return;
        }
        throw std::runtime_error("Jasmin: predicates with quantifiers/formula "
                                 "calls are not in mandatory subset");
    }

    void emitRuntimeCheck(const Predicate* predicate,
                          const std::string& message,
                          std::ostream& out)
    {
        const std::string success = label("contract_ok");
        const std::string failure = label("contract_fail");
        branch(predicate, success, failure, out);
        out << failure << ":\n"
            << "  new java/lang/IllegalStateException\n"
            << "  dup\n"
            << "  ldc \"" << message << "\"\n"
            << "  invokespecial "
               "java/lang/IllegalStateException/<init>(Ljava/lang/String;)V\n"
            << "  athrow\n"
            << success << ":\n";
    }

    void statement(const Statement* s, std::ostream& out)
    {
        if (!s)
            return;
        if (auto* a = dynamic_cast<const AssignmentStmt*>(s)) {
            expression(a->value.get(), out);
            store(out, typeOf(a->target), slot(a->target));
            return;
        }
        if (auto* a = dynamic_cast<const ArrayAssignmentStmt*>(s)) {
            load(out, Type::IntArray, slot(a->arrayName));
            expression(a->index.get(), out);
            expression(a->value.get(), out);

            out << "  invokevirtual "
                   "ImmutableIntArray/with(II)LImmutableIntArray;\n";

            store(out, Type::IntArray, slot(a->arrayName));

            return;
        }
        if (auto* t = dynamic_cast<const TupleAssignmentStmt*>(s)) {
            if (!t->call)
                throw std::runtime_error("Jasmin: missing tuple call");
            auto it = signatures_.find(t->call->name);
            if (it == signatures_.end())
                throw std::runtime_error("Jasmin: unknown tuple function "
                                         + t->call->name);
            for (const auto& a : t->call->args)
                expression(a.get(), out);
            out << "  invokestatic " << owner_ << "/" << t->call->name
                << it->second.args << "[I\n";
            const int temp = nextLocal_++;
            out << "  astore " << temp << "\n";
            for (std::size_t i = 0; i < t->targets.size(); ++i) {
                out << "  aload " << temp << "\n  ldc " << i << "\n  iaload\n";
                store(out, typeOf(t->targets[i]), slot(t->targets[i]));
            }
            return;
        }
        if (auto* b = dynamic_cast<const BlockStmt*>(s)) {
            for (const auto& x : b->body)
                statement(x.get(), out);
            return;
        }
        if (auto* i = dynamic_cast<const IfStmt*>(s)) {
            std::string yes = label("if_yes"), no = label("if_no"),
                        end = label("if_end");
            branch(i->condition.get(), yes, no, out);
            out << yes << ":\n";
            statement(i->thenBranch.get(), out);
            out << "  goto " << end << "\n" << no << ":\n";
            statement(i->elseBranch.get(), out);
            out << end << ":\n";
            return;
        }
        if (auto* w = dynamic_cast<const WhileStmt*>(s)) {
            std::string head = label("while_head"), body = label("while_body"),
                        end = label("while_end");
            out << head << ":\n";
            branch(w->condition.get(), body, end, out);
            out << body << ":\n";
            statement(w->body.get(), out);
            out << "  goto " << head << "\n" << end << ":\n";
            return;
        }
        if (auto* a = dynamic_cast<const AssertStmt*>(s)) {
            if (runtimeAsserts_)
                emitRuntimeCheck(a->predicate.get(), "assertion failed", out);
            return;
        }
        if (auto* a = dynamic_cast<const AssumeStmt*>(s)) {
            if (runtimeAsserts_)
                emitRuntimeCheck(a->predicate.get(), "assumption failed", out);
            return;
        }
        throw std::runtime_error("Jasmin: unsupported statement node");
    }

    void emitReturn(std::ostream& out)
    {
        if (fn_.returns.empty()) {
            out << "  return\n";
            return;
        }
        if (fn_.returns.size() == 1) {
            const auto& r = fn_.returns.front();
            load(out, r->type, slot(r->name));
            out << (r->type == Type::Int ? "  ireturn\n" : "  areturn\n");
            return;
        }
        out << "  ldc " << fn_.returns.size() << "\n  newarray int\n";
        for (std::size_t i = 0; i < fn_.returns.size(); ++i) {
            out << "  dup\n  ldc " << i << "\n";
            load(out, Type::Int, slot(fn_.returns[i]->name));
            out << "  iastore\n";
        }
        out << "  areturn\n";
    }
};

std::string signatureOf(const FunctionDecl& fn)
{
    std::string d = "(";
    for (const auto& p : fn.parameters)
        d += descriptor(p->type);
    d += ")";
    if (fn.returns.empty())
        return d + "V";
    if (fn.returns.size() > 1)
        return d + "[I";
    return d + descriptor(fn.returns.front()->type);
}
}
std::string JasminGenerator::generate(const Module& module,
                                      const std::string& className,
                                      const std::string& entryFunction,
                                      bool runtimeAsserts) const
{
    std::unordered_map<std::string, Signature> signatures;
    const FunctionDecl* entry = nullptr;

    for (const auto& d : module.declarations) {
        if (auto* fn = dynamic_cast<const FunctionDecl*>(d.get())) {
            Signature sig;
            sig.returns = fn->returns.size();
            sig.args = "(";

            for (const auto& p : fn->parameters)
                sig.args += descriptor(p->type);

            sig.args += ")";

            if (fn->returns.empty())
                sig.result = "V";
            else if (fn->returns.size() > 1)
                sig.result = "[I";
            else
                sig.result = descriptor(fn->returns.front()->type);

            signatures.emplace(fn->name, std::move(sig));

            if (fn->name == entryFunction)
                entry = fn;
        }
    }

    if (!entryFunction.empty() && !entry)
        throw std::runtime_error("unknown entry function: " + entryFunction);

    std::ostringstream out;

    out << ".class public final " << className
        << "\n.super java/lang/Object\n\n";

    out << ".method public <init>()V\n"
        << "  .limit stack 1\n"
        << "  .limit locals 1\n"
        << "  aload_0\n"
        << "  invokespecial java/lang/Object/<init>()V\n"
        << "  return\n"
        << ".end method\n\n";

    for (const auto& d : module.declarations) {
        if (auto* fn = dynamic_cast<const FunctionDecl*>(d.get())) {
            MethodEmitter emitter(*fn, signatures, className, runtimeAsserts);
            out << emitter.emit();
        }
    }

    if (entry) {
        const std::size_t paramCount = entry->parameters.size();

        const int scratch = 1 + static_cast<int>(paramCount);

        const int stringSlot = scratch;
        const int partsSlot = scratch + 1;
        const int rawArraySlot = scratch + 2;
        const int indexSlot = scratch + 3;
        const int interiorSlot = scratch + 4;

        out << ".method public static main([Ljava/lang/String;)V\n"
            << "  .limit stack 16\n"
            << "  .limit locals " << scratch + 5 << "\n";

        out << "  aload_0\n"
            << "  arraylength\n"
            << "  ldc " << paramCount << "\n"
            << "  if_icmpeq run_args_ok\n"
            << "  new java/lang/IllegalArgumentException\n"
            << "  dup\n"
            << "  ldc \"Wrong number of arguments\"\n"
            << "  invokespecial java/lang/IllegalArgumentException/<init>"
               "(Ljava/lang/String;)V\n"
            << "  athrow\n"
            << "run_args_ok:\n";

        for (std::size_t i = 0; i < paramCount; ++i) {
            const auto& parameter = entry->parameters[i];
            const int paramSlot = 1 + static_cast<int>(i);

            if (parameter->type == Type::Int) {
                out << "  aload_0\n"
                    << "  ldc " << i << "\n"
                    << "  aaload\n"
                    << "  invokestatic java/lang/Integer/parseInt"
                       "(Ljava/lang/String;)I\n"
                    << "  istore " << paramSlot << "\n";
            }
            else if (parameter->type == Type::IntArray) {
                const std::string prefix = "run_array_" + std::to_string(i);

                const std::string loop = prefix + "_loop";
                const std::string end = prefix + "_end";
                const std::string empty = prefix + "_empty";
                const std::string done = prefix + "_done";
                const std::string invalid = prefix + "_invalid";

                out << "  aload_0\n"
                    << "  ldc " << i << "\n"
                    << "  aaload\n"
                    << "  astore " << stringSlot << "\n";

                out << "  aload " << stringSlot << "\n"
                    << "  invokevirtual java/lang/String/length()I\n"
                    << "  iconst_2\n"
                    << "  if_icmplt " << invalid << "\n";

                out << "  aload " << stringSlot << "\n"
                    << "  iconst_0\n"
                    << "  invokevirtual java/lang/String/charAt(I)C\n"
                    << "  bipush 91\n"
                    << "  if_icmpne " << invalid << "\n";

                out << "  aload " << stringSlot << "\n"
                    << "  aload " << stringSlot << "\n"
                    << "  invokevirtual java/lang/String/length()I\n"
                    << "  iconst_1\n"
                    << "  isub\n"
                    << "  invokevirtual java/lang/String/charAt(I)C\n"
                    << "  bipush 93\n"
                    << "  if_icmpne " << invalid << "\n";

                out << "  aload " << stringSlot << "\n"
                    << "  iconst_1\n"
                    << "  aload " << stringSlot << "\n"
                    << "  invokevirtual java/lang/String/length()I\n"
                    << "  iconst_1\n"
                    << "  isub\n"
                    << "  invokevirtual java/lang/String/substring(II)"
                       "Ljava/lang/String;\n"
                    << "  invokevirtual java/lang/String/trim()"
                       "Ljava/lang/String;\n"
                    << "  astore " << interiorSlot << "\n";

                out << "  aload " << interiorSlot << "\n"
                    << "  invokevirtual java/lang/String/isEmpty()Z\n"
                    << "  ifne " << empty << "\n";

                out << "  aload " << interiorSlot << "\n"
                    << "  ldc \",\"\n"
                    << "  invokevirtual java/lang/String/split"
                       "(Ljava/lang/String;)[Ljava/lang/String;\n"
                    << "  astore " << partsSlot << "\n";

                out << "  aload " << partsSlot << "\n"
                    << "  arraylength\n"
                    << "  newarray int\n"
                    << "  astore " << rawArraySlot << "\n";

                out << "  iconst_0\n"
                    << "  istore " << indexSlot << "\n";

                out << loop << ":\n"
                    << "  iload " << indexSlot << "\n"
                    << "  aload " << partsSlot << "\n"
                    << "  arraylength\n"
                    << "  if_icmpge " << end << "\n"

                    << "  aload " << rawArraySlot << "\n"
                    << "  iload " << indexSlot << "\n"
                    << "  aload " << partsSlot << "\n"
                    << "  iload " << indexSlot << "\n"
                    << "  aaload\n"
                    << "  invokevirtual java/lang/String/trim()"
                       "Ljava/lang/String;\n"
                    << "  invokestatic java/lang/Integer/parseInt"
                       "(Ljava/lang/String;)I\n"
                    << "  iastore\n"

                    << "  iinc " << indexSlot << " 1\n"
                    << "  goto " << loop << "\n";

                out << end << ":\n"
                    << "  aload " << rawArraySlot << "\n"
                    << "  invokestatic ImmutableIntArray/of([I)"
                       "LImmutableIntArray;\n"
                    << "  astore " << paramSlot << "\n"
                    << "  goto " << done << "\n";

                out << empty << ":\n"
                    << "  iconst_0\n"
                    << "  newarray int\n"
                    << "  invokestatic ImmutableIntArray/of([I)"
                       "LImmutableIntArray;\n"
                    << "  astore " << paramSlot << "\n"
                    << "  goto " << done << "\n";

                out << invalid << ":\n"
                    << "  new java/lang/IllegalArgumentException\n"
                    << "  dup\n"
                    << "  ldc \"Expected int[] argument like [1,2,3]\"\n"
                    << "  invokespecial java/lang/IllegalArgumentException/"
                       "<init>(Ljava/lang/String;)V\n"
                    << "  athrow\n";

                out << done << ":\n";
            }
            else {
                throw std::runtime_error("run: unsupported parameter type");
            }
        }

        for (std::size_t i = 0; i < paramCount; ++i) {
            const auto& parameter = entry->parameters[i];
            const int paramSlot = 1 + static_cast<int>(i);

            out << "  " << (parameter->type == Type::Int ? "iload " : "aload ")
                << paramSlot << "\n";
        }

        const Signature& sig = signatures.at(entry->name);

        out << "  invokestatic " << className << "/" << entry->name << sig.args
            << sig.result << "\n";

        if (entry->returns.empty()) {
            out << "  getstatic java/lang/System/out "
                   "Ljava/io/PrintStream;\n"
                << "  ldc \"OK\"\n"
                << "  invokevirtual java/io/PrintStream/println"
                   "(Ljava/lang/String;)V\n";
        }
        else if (entry->returns.size() == 1
                 && entry->returns.front()->type == Type::Int)
        {
            out << "  getstatic java/lang/System/out "
                   "Ljava/io/PrintStream;\n"
                << "  swap\n"
                << "  invokevirtual java/io/PrintStream/println(I)V\n";
        }
        else if (entry->returns.size() > 1) {
            out << "  invokestatic java/util/Arrays/toString([I)"
                   "Ljava/lang/String;\n"
                << "  getstatic java/lang/System/out "
                   "Ljava/io/PrintStream;\n"
                << "  swap\n"
                << "  invokevirtual java/io/PrintStream/println"
                   "(Ljava/lang/String;)V\n";
        }
        else {

            out << "  astore_1\n"
                << "  new java/lang/StringBuilder\n"
                << "  dup\n"
                << "  invokespecial java/lang/StringBuilder/<init>()V\n"
                << "  ldc \"[\"\n"
                << "  invokevirtual java/lang/StringBuilder/append"
                   "(Ljava/lang/String;)Ljava/lang/StringBuilder;\n"
                << "  astore_2\n"
                << "  iconst_0\n"
                << "  istore_3\n"
                << "array_print_loop:\n"
                << "  iload_3\n"
                << "  aload_1\n"
                << "  invokevirtual ImmutableIntArray/length()I\n"
                << "  if_icmpge array_print_end\n"
                << "  iload_3\n"
                << "  ifeq array_print_first\n"
                << "  aload_2\n"
                << "  ldc \", \"\n"
                << "  invokevirtual java/lang/StringBuilder/append"
                   "(Ljava/lang/String;)Ljava/lang/StringBuilder;\n"
                << "  astore_2\n"
                << "array_print_first:\n"
                << "  aload_2\n"
                << "  aload_1\n"
                << "  iload_3\n"
                << "  invokevirtual ImmutableIntArray/get(I)I\n"
                << "  invokevirtual java/lang/StringBuilder/append"
                   "(I)Ljava/lang/StringBuilder;\n"
                << "  astore_2\n"
                << "  iinc 3 1\n"
                << "  goto array_print_loop\n"
                << "array_print_end:\n"
                << "  aload_2\n"
                << "  ldc \"]\"\n"
                << "  invokevirtual java/lang/StringBuilder/append"
                   "(Ljava/lang/String;)Ljava/lang/StringBuilder;\n"
                << "  astore_2\n"
                << "  getstatic java/lang/System/out "
                   "Ljava/io/PrintStream;\n"
                << "  aload_2\n"
                << "  invokevirtual java/lang/StringBuilder/toString()"
                   "Ljava/lang/String;\n"
                << "  invokevirtual java/io/PrintStream/println"
                   "(Ljava/lang/String;)V\n";
        }

        out << "  return\n"
            << ".end method\n\n";
    }

    return out.str();
}