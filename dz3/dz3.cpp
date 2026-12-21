
#include "dfa/dfa.hpp"
#include "dz3.h"
#include "parser/parser.hpp";
#include "semantic_analyzer/SemanticAnalyzer.hpp"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
using namespace std;

std::string readFile(const std::string& filename)
{
    std::ifstream file(filename);

    if (!file.is_open())
        throw std::runtime_error("Cannot open file: " + filename);

    std::stringstream buffer;
    buffer << file.rdbuf();

    return buffer.str();
}

int main()
{
    DFA dfa;

    if (!loadDFA(dfa, CONFIG_PATH "/resources/lexer.dfa")) {
        std::cout << "loading ERROR" << '\n';
    }

    try {
        std::string source =
            readFile(CONFIG_PATH "/programm.txt");
        Parser par(source, dfa);

        auto tmp = par.parseModule();
        if (tmp != nullptr) {
            SemanticAnalyzer analyzer(*tmp);

            if (!analyzer.analyze()) {
                analyzer.printErrors(std::cerr);
                //return 1;
            }
            else {
                std::cout << "Semantic errors not found\n";
            }

            std::ofstream output(CONFIG_PATH "/programm_typed.json");

            if (!output) {
                std::cerr << "Cannot open program.typed.json\n";
                return 1;
            }

            output << tmp->toJson().dump(4);
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
    }


    return 0;
}
