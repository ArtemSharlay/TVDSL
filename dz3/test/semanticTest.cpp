#include <gtest/gtest.h>

#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "ast/Declaration.hpp"
#include "ast/Expression.hpp"

#include "ast/Predicate.hpp"
#include "ast/Statement.hpp"
#include "dfa/dfa.hpp"
#include "parser/parser.hpp"
#include "semantic_analyzer/SemanticAnalyzer.hpp"


static std::unique_ptr<Module> parseSource(const std::string& source)
{
    DFA dfa;

    if (!loadDFA(dfa, CONFIG_PATH "/resources/lexer.dfa")) {
        std::cout << "loading ERROR" << '\n';
    }

    try {
        Parser par(source, dfa);
        auto tmp = par.parseModule();
        return tmp;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
    }
}

static bool hasErrorContaining(const SemanticAnalyzer& analyzer,
                               const std::string& text)
{
    const auto& errors = analyzer.errors();

    return std::any_of(
        errors.begin(), errors.end(), [&](const std::string& error) {
            return error.find(text) != std::string::npos;
        });
}

static bool hasPositionedError(const SemanticAnalyzer& analyzer)
{
    const auto& errors = analyzer.errors();

    return std::any_of(
        errors.begin(), errors.end(), [](const std::string& error) {
            // ќжидаемый формат: row:col: описание
            const auto first = error.find(':');
            if (first == std::string::npos)
                return false;

            const auto second = error.find(':', first + 1);
            return second != std::string::npos;
        });
}

static std::string errorsToString(const SemanticAnalyzer& analyzer)
{
    std::ostringstream out;
    analyzer.printErrors(out);
    return out.str();
}


class SemanticAnalyzerTest : public ::testing::Test
{
protected:
    std::unique_ptr<Module> module;

    std::unique_ptr<SemanticAnalyzer> analyzer;

    void analyze(const std::string& source)
    {
        module = parseSource(source);

        ASSERT_NE(module, nullptr);

        analyzer = std::make_unique<SemanticAnalyzer>(*module);
    }

    bool runAnalysis()
    {
        return analyzer->analyze();
    }
};

TEST_F(SemanticAnalyzerTest, ValidIntegerFunction)
{
    analyze(R"(
        sum(a: int, b: int)
        returns result: int
        {
            result = a + b;
        }
    )");

    EXPECT_TRUE(runAnalysis()) << "Errors:\n" << errorsToString(*analyzer);
}


TEST_F(SemanticAnalyzerTest, ValidArrayOperations)
{
    analyze(R"(
        getElement(a: int[])
        returns result: int
        {
            result = a[0];
        }
    )");

    EXPECT_TRUE(runAnalysis()) << errorsToString(*analyzer);
}

TEST_F(SemanticAnalyzerTest, InferLocalVariableType)
{
    analyze(R"(
        calculate(a: int)
        returns result: int
        {
            temp = a + 10;
            result = temp;
        }
    )");

    EXPECT_TRUE(runAnalysis()) << errorsToString(*analyzer);
}


TEST_F(SemanticAnalyzerTest, ValidFunctionCall)
{
    analyze(R"(
        increment(x: int)
        returns result: int
        {
            result = x + 1;
        }

        calculate(a: int)
        returns result: int
        {
            result = increment(a);
        }
    )");

    EXPECT_TRUE(runAnalysis()) << errorsToString(*analyzer);
}


TEST_F(SemanticAnalyzerTest, UnknownVariable)
{
    analyze(R"(
        calculate()
        returns result: int
        {
            result = unknownVariable;
        }
    )");

    EXPECT_FALSE(runAnalysis());

    EXPECT_TRUE(hasErrorContaining(*analyzer, "unknownVariable"))
        << errorsToString(*analyzer);
}

TEST_F(SemanticAnalyzerTest, DuplicateVariableDeclaration)
{
    analyze(R"(
        calculate(a: int, a: int)
        returns result: int
        {
            result = a;
        }
    )");

    EXPECT_FALSE(runAnalysis());

    EXPECT_TRUE(hasErrorContaining(*analyzer, "a"))
        << errorsToString(*analyzer);
}

TEST_F(SemanticAnalyzerTest, IncompatibleAssignmentTypes)
{
    analyze(R"(
        calculate(a: int[])
        returns result: int
        {
            result = a;
        }
    )");

    EXPECT_FALSE(runAnalysis());

    EXPECT_TRUE(hasErrorContaining(*analyzer, "expected type int"))
        << errorsToString(*analyzer);
}

TEST_F(SemanticAnalyzerTest, WrongNumberOfArguments)
{
    analyze(R"(
        sum(a: int, b: int)
        returns result: int
        {
            result = a + b;
        }

        calculate()
        returns result: int
        {
            result = sum(10);
        }
    )");

    EXPECT_FALSE(runAnalysis());

    EXPECT_TRUE(hasErrorContaining(*analyzer, "argument"))
        << errorsToString(*analyzer);
}


TEST_F(SemanticAnalyzerTest, UnknownFunction)
{
    analyze(R"(
        calculate(a: int)
        returns result: int
        {
            result = missingFunction(a);
        }
    )");

    EXPECT_FALSE(runAnalysis());

    EXPECT_TRUE(hasErrorContaining(*analyzer, "missingFunction"))
        << errorsToString(*analyzer);
}

TEST_F(SemanticAnalyzerTest, ErrorContainsPositionAndDescription)
{
    analyze(R"(
        calculate(a: int)
        returns result: int
        {
            result = unknownVariable;
        }
    )");

    EXPECT_FALSE(runAnalysis());

    ASSERT_FALSE(analyzer->errors().empty());

    EXPECT_TRUE(hasPositionedError(*analyzer)) << errorsToString(*analyzer);

    EXPECT_TRUE(hasErrorContaining(*analyzer, "unknownVariable"))
        << errorsToString(*analyzer);
}