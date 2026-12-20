#include <gtest/gtest.h>
#include <stdexcept>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <iostream>
#include <windows.h>

namespace fs = std::filesystem;

static std::string compilerPath;

struct RunResult
{
    int exitCode;
    std::string output;
};

class FunnyTest : public ::testing::Test
{
protected:
    static inline int counter = 0;
    fs::path sourceFile;

    void SetUp() override
    {
        sourceFile = fs::temp_directory_path()
                     / ("funny_test_" + std::to_string(++counter) + ".funny");
    }

void TearDown() override
    {
        std::cerr << "\nTest source preserved: " << sourceFile << "\n";
    }

    static std::string quote(const std::string& value)
    {
        // Для Windows CMD.
        std::string result = "\"";
        for (char c : value) {
            if (c == '"')
                result += "\\";
            result += c;
        }
        result += "\"";
        return result;
    }

   RunResult run(const std::string& source,
                  const std::string& function,
                  const std::vector<std::string>& arguments = {})
    {
        {
            std::ofstream file(sourceFile);
            if (!file.is_open()) {
                throw std::runtime_error("Cannot create temporary Funny file");
            }
            file << source;
        }

        std::string command = quote(compilerPath) + " run "
                              + quote(sourceFile.string()) + " " + function;

        for (const auto& arg : arguments) {
            command += " " + quote(arg);
        }

        command += " --jasmin " + quote(FUNNY_JASMIN_JAR);

        SECURITY_ATTRIBUTES sa {};
        sa.nLength = sizeof(sa);
        sa.bInheritHandle = TRUE;

        HANDLE readPipe = nullptr;
        HANDLE writePipe = nullptr;

        if (!CreatePipe(&readPipe, &writePipe, &sa, 0)) {
            throw std::runtime_error("CreatePipe failed");
        }

        SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

        STARTUPINFOA startup {};
        startup.cb = sizeof(startup);
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdOutput = writePipe;
        startup.hStdError = writePipe;
        startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

        PROCESS_INFORMATION process {};

        std::string commandLine = command;

        std::vector<char> mutableCommand(commandLine.begin(),
                                         commandLine.end());
        mutableCommand.push_back('\0');

 BOOL created = CreateProcessA(compilerPath.c_str(),
                                      mutableCommand.data(),
                                      nullptr,
                                      nullptr,
                                      TRUE,
                                      CREATE_NO_WINDOW,
                                      nullptr,
                                      FUNNY_PROJECT_DIR,
                                      &startup,
                                      &process);

        CloseHandle(writePipe);

        if (!created) {
            CloseHandle(readPipe);
            throw std::runtime_error("CreateProcess failed: "
                                     + std::to_string(GetLastError()));
        }

        std::string output;
        char buffer[1024];
        DWORD bytesRead;

        while (ReadFile(readPipe, buffer, sizeof(buffer), &bytesRead, nullptr)
               && bytesRead > 0)
        {
            output.append(buffer, bytesRead);
        }

        CloseHandle(readPipe);

        WaitForSingleObject(process.hProcess, INFINITE);

        DWORD exitCode = 0;
        GetExitCodeProcess(process.hProcess, &exitCode);

        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);

        return { static_cast<int>(exitCode), output };
    }
    void expectSuccess(const RunResult& result, const std::string& expected)
    {
        ASSERT_EQ(result.exitCode, 0) << "Command failed:\n" << result.output;

        EXPECT_NE(result.output.find(expected), std::string::npos)
            << "Expected: " << expected << "\nActual output:\n"
            << result.output;
    }

    void expectFailure(const RunResult& result)
    {
        EXPECT_NE(result.exitCode, 0) << result.output;
    }
};

// 1. Арифметика, if, while.
TEST_F(FunnyTest, ArithmeticIfWhile)
{
    const std::string source = R"(
        calculate(n:int) returns result:int uses i:int {
            result = 0;
            i = 1;

            while (i <= n) {
                if (i > 3) {
                    result = result + i;
                } else {
                    result = result + 0;
                }

                i = i + 1;
            }
        }
    )";

    auto result = run(source, "calculate", { "6" });
    expectSuccess(result, "15");
}

// 2. Копирование массива, расширение пустого массива,
//    длина и нули в пропущенных позициях.
TEST_F(FunnyTest, ArrayCopyAndExtension)
{
    const std::string source = R"(
        extend(a:int[]) returns b:int[] {
            b = a;
            b[3] = 7;

            assert length(b) == 4;
            assert b[0] == 0;
            assert b[1] == 0;
            assert b[2] == 0;
        }

        copyArray(a:int[]) returns b:int[] {
            b = a;
            b[0] = 9;

            assert a[0] == 1;
        }
    )";

    auto emptyResult = run(source, "extend", { "[]" });
    expectSuccess(emptyResult, "[0, 0, 0, 7]");

    auto copyResult = run(source, "copyArray", { "[1,2]" });
    expectSuccess(copyResult, "[9, 2]");
}

// 3. Многозначный возврат, requires, ensures,
//    invariant цикла.
TEST_F(FunnyTest, MultipleReturnAndContracts)
{
    const std::string source = R"(
        minmax(a:int[])
            requires length(a) > 0
            returns mn:int, mx:int
            ensures mn <= mx
            uses i:int
        {
            mn = a[0];
            mx = a[0];
            i = 1;

            while (i < length(a))
                invariant i >= 1 and i <= length(a)
            {
                if (a[i] < mn) {
                    mn = a[i];
                }

                if (a[i] > mx) {
                    mx = a[i];
                }

                i = i + 1;
            }
        }
    )";

    auto result = run(source, "minmax", { "[11,9,15,3]" });
    expectSuccess(result, "[3, 15]");
}

// 4. Демонстрация assert и assume.
TEST_F(FunnyTest, AssertAssumeDemo)
{
    const std::string source = R"(
        check(n:int) returns result:int {
            assume n >= 0;

            result = n * 2;

            assert result >= 0;
        }
    )";

    auto result = run(source, "check", { "5" });
    expectSuccess(result, "10");
}

// 5. Рекурсия.
TEST_F(FunnyTest, Recursion)
{
    const std::string source = R"(
        factorial(n:int) returns result:int {
            if (n <= 1) {
                result = 1;
            } else {
                result = n * factorial(n - 1);
            }
        }
    )";

    auto result = run(source, "factorial", { "5" });
    expectSuccess(result, "120");
}

// 6. Синтаксическая ошибка.
TEST_F(FunnyTest, SyntaxErrors)
{
    const std::string source = R"(
        broken(n:int) returns result:int {
            result = n + ;
        }
    )";

    auto result = run(source, "broken", { "1" });
    expectFailure(result);
}

// 7. Ошибки типов, неправильный кортеж,
//    неправильное количество аргументов.
TEST_F(FunnyTest, TypeTupleAndArgumentErrors)
{
    const std::string typeError = R"(
        wrongType(a:int[]) returns result:int {
            result = a;
        }
    )";

    expectFailure(run(typeError, "wrongType", { "[1,2]" }));

    const std::string tupleError = R"(
        pair(n:int) returns x:int, y:int {
            x = n;
            y = n + 1;
        }

        caller() returns result:int {
            result = pair(1);
        }
    )";

    expectFailure(run(tupleError, "caller"));

    const std::string argumentError = R"(
        add(a:int, b:int) returns result:int {
            result = a + b;
        }
    )";

    expectFailure(run(argumentError, "add", { "1" }));
}



// 8. Чтение за границами и запись по отрицательному индексу.
TEST_F(FunnyTest, ArrayBounds)
{
    const std::string readSource = R"(
        readBad(a:int[]) returns result:int {
            result = a[10];
        }
    )";

    auto readResult = run(readSource, "readBad", { "[1,2]" });
    expectFailure(readResult);

    const std::string writeSource = R"(
        writeBad(a:int[]) returns result:int[] {
            a[-1] = 5;
            result = a;
        }
    )";

    auto writeResult = run(writeSource, "writeBad", { "[1,2]" });
    expectFailure(writeResult);
}

// 9. Деление на ноль — исключение JVM.
TEST_F(FunnyTest, DivisionByZero)
{
    const std::string source = R"(
        divide(a:int, b:int) returns result:int {
            result = a / b;
        }
    )";

    auto result = run(source, "divide", { "10", "0" });
    expectFailure(result);
}

int main(int argc, char** argv)
{
    compilerPath = FUNNY_COMPILER_EXE;

    
    fs::current_path(FUNNY_PROJECT_DIR);

    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}