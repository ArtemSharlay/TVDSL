#include "dfa/dfa.hpp"
#include "ir/IR.hpp"
#include "jvm/JasminGenerator.hpp"
#include "parser/parser.hpp"
#include "semantic_analyzer/semanticAnalyzer.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static std::string readFile(const fs::path& path)
{
    std::ifstream in(path);
    if (!in)
        throw std::runtime_error("cannot open input file: " + path.string());
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

static void writeFile(const fs::path& path, const std::string& value)
{
    std::ofstream out(path);
    if (!out)
        throw std::runtime_error("cannot write file: " + path.string());
    out << value;
}

static std::string shellQuote(const std::string& value)
{
#ifdef _WIN32
    std::string result = "\"";

    for (char c : value) {
        if (c == '"')
            result += "\\\"";
        else
            result += c;
    }

    result += "\"";
    return result;
#else
    std::string result = "'";

    for (char c : value) {
        if (c == '\'')
            result += "'\\''";
        else
            result += c;
    }

    result += "'";
    return result;
#endif
}

static fs::path findDfa(const fs::path& executableDir)
{
    const std::vector<fs::path> candidates = {
        "resources/lexer.dfa",
        "../resources/lexer.dfa",
        executableDir / "../resources/lexer.dfa",
        executableDir / "../../resources/lexer.dfa"
    };
    for (const auto& candidate : candidates) {
        if (fs::exists(candidate))
            return fs::absolute(candidate);
    }
    throw std::runtime_error("cannot find resources/lexer.dfa");
}

static void usage()
{
    std::cerr << "Usage:\n"
              << "  funnyc compile <input.funny> [-o output-dir]"
                 " [--class ClassName] [--runtime runtime.jar]"
                 " [--jasmin jasmin.jar] [--runtime-asserts]\n"
              << "  funnyc run <input.funny> <function> [args...]"
                 " [-o output-dir] [--class ClassName]"
                 " [--runtime runtime.jar] [--jasmin jasmin.jar] "
                 "[--runtime-asserts]\n";
}

int main(int argc, char** argv)
{
    try {
        if (argc < 2) {
            usage();
            return 2;
        }

        std::string mode = "compile";
        int argIndex = 1;

        if (std::string(argv[argIndex]) == "compile"
            || std::string(argv[argIndex]) == "run")
        {
            mode = argv[argIndex++];
        }

        if (argIndex >= argc) {
            usage();
            return 2;
        }

        fs::path input = argv[argIndex++];
        fs::path outputDir = "out";
        std::string className = "Main";
        std::string runtimeJar;
        std::string jasminJar;
        std::string entryFunction;
        bool runtimeAsserts = false;
        std::vector<std::string> runArguments;

        if (mode == "run") {
            if (argIndex >= argc) {
                throw std::runtime_error("run requires a function name");
            }

            entryFunction = argv[argIndex++];
        }

        for (int i = argIndex; i < argc; ++i) {
            const std::string arg = argv[i];

            if (arg == "--runtime-asserts") {
                runtimeAsserts = true;
            }
            else if (arg == "-o" && i + 1 < argc) {
                outputDir = argv[++i];
            }
            else if (arg == "--class" && i + 1 < argc) {
                className = argv[++i];
            }
            else if (arg == "--runtime" && i + 1 < argc) {
                runtimeJar = argv[++i];
            }
            else if (arg == "--jasmin" && i + 1 < argc) {
                jasminJar = argv[++i];
            }
            else if (mode == "run" && arg.rfind("--", 0) != 0) {
                runArguments.push_back(arg);
            }
            else {
                usage();
                return 2;
            }
        }

        if (!std::regex_match(className, std::regex("[A-Za-z_][A-Za-z0-9_]*")))
        {
            throw std::runtime_error("invalid Java class name: " + className);
        }

        if (runtimeJar.empty()) {
            const std::vector<fs::path> runtimeCandidates = {
                fs::current_path() / "funny-runtime.jar",
                fs::absolute(argv[0]).parent_path() / "funny-runtime.jar",
                fs::absolute(argv[0]).parent_path() / "../funny-runtime.jar",
                fs::absolute(argv[0]).parent_path() / "../../funny-runtime.jar"
            };

            for (const auto& candidate : runtimeCandidates) {
                if (fs::exists(candidate)) {
                    runtimeJar = fs::absolute(candidate).string();
                    break;
                }
            }
        }

        if (runtimeJar.empty()) {
            throw std::runtime_error(
                "cannot find funny-runtime.jar. "
                "Place it in the project root or pass --runtime");
        }
        if (jasminJar.empty()) {
            if (const char* env = std::getenv("JASMIN_JAR"))
                jasminJar = env;
        }
        if (jasminJar.empty())
            throw std::runtime_error("Jasmin assembler is required: pass "
                                     "--jasmin jasmin.jar or set JASMIN_JAR");

        DFA dfa;
        const fs::path dfaPath = findDfa(fs::absolute(argv[0]).parent_path());
        if (!loadDFA(dfa, dfaPath.string()))
            throw std::runtime_error("cannot load DFA: " + dfaPath.string());

        const std::string source = readFile(input);
        Parser parser(source, dfa);
        auto module = parser.parseModule();
        if (!module || !parser.errors.empty()) {
            if (parser.errors.empty()) {
                std::cerr << "Parser error: parseModule() returned nullptr "
                             "without diagnostics\n";
            }
            for (const auto& error : parser.errors)
                std::cerr << "syntax error: " << error.what() << '\n';
            return 1;
        }

        SemanticAnalyzer semantic(*module);
        if (!semantic.analyze()) {
            std::cerr << "Semantic analysis failed:\n";
            semantic.printErrors(std::cerr);
            return 1;
        }

        fs::create_directories(outputDir);

        std::ostringstream tokenDump;
        for (const auto& token : parser.tokens) {
            tokenDump << token.row << ':' << token.column << ' ' << token.token
                      << ' ' << token.lexeme << '\n';
        }
        writeFile(outputDir / (className + ".tokens.txt"), tokenDump.str());
        writeFile(outputDir / (className + ".ast.json"),
                  module->toJson().dump(2));

        IRGenerator irGenerator;
        IRProgram ir = irGenerator.generate(*module);
        writeFile(outputDir / (className + ".before.ir"), ir.toString());
        ir.buildCFG();
        writeFile(outputDir / (className + ".before.cfg.dot"), ir.cfg.toDot());

        OptimizationOptions optimizationOptions;
        ir.optimize(optimizationOptions);
        ir.buildCFG();
        writeFile(outputDir / (className + ".ir"), ir.toString());
        writeFile(outputDir / (className + ".cfg.dot"), ir.cfg.toDot());

        JasminGenerator generator;
        const std::string jasminSource = generator.generate(
            *module, className, entryFunction, runtimeAsserts);
        const fs::path jasminFile = outputDir / (className + ".j");
        writeFile(jasminFile, jasminSource);

        const std::string command =
            "java -jar " + shellQuote(fs::absolute(jasminJar).string()) + " -d "
            + shellQuote(fs::absolute(outputDir).string()) + " "
            + shellQuote(fs::absolute(jasminFile).string());

        std::cout << "Running Jasmin:\n" << command << '\n';

        const int status = std::system(command.c_str());
        if (status != 0)
            throw std::runtime_error("Jasmin assembler failed with exit code "
                                     + std::to_string(status));

        std::cout << "Generated: " << (outputDir / (className + ".class"))
                  << '\n';
        std::cout << "Jasmin source: " << jasminFile << '\n';
        if (mode == "run") {
            const std::string javaClassPath =
                fs::absolute(outputDir).string() + ";"
                + fs::absolute(runtimeJar).string();

            std::string command =
                "java -cp " + shellQuote(javaClassPath) + " " + className;

            for (const auto& arg : runArguments) {
                command += " " + shellQuote(arg);
            }

            std::cout << "Running program:\n" << command << '\n';

            const int runStatus = std::system(command.c_str());

            if (runStatus != 0) {
                std::cerr << "EXCEPTION: JVM process failed\n";
                return 2;
            }
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "funnyc: " << error.what() << '\n';
        return 1;
    }
}
