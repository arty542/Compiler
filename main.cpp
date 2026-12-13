#include "ast.h"
#include "citu.h"
#include "semantic.h"

#include <cstdlib>

#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct Options {
    const char* source_path = nullptr;
    std::string_view mode;
};

bool parse_arguments(int argc, char** argv, Options& options)
{
    options.mode = argc == 3 ? argv[2] : "";
    const bool known_mode = options.mode.empty() || options.mode == "--check" ||
                            options.mode == "--codegen" || options.mode == "--ast";
    if (argc < 2 || argc > 3 || !known_mode) {
        std::cerr << "Usage: citu <source.citu> [--check|--codegen|--ast]\n";
        return false;
    }
    options.source_path = argv[1];
    return true;
}

bool read_source_file(const char* path, std::string& source)
{
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        std::cerr << "Cannot open " << path << ".\n";
        return false;
    }

    char chunk[8192];
    while (input.read(chunk, sizeof chunk) || input.gcount() != 0) {
        source.append(chunk, static_cast<std::size_t>(input.gcount()));
    }
    if (!input.eof() || input.bad()) {
        std::cerr << "Cannot read " << path << ".\n";
        return false;
    }
    return true;
}

/* Builds the AST and prints it, for the --ast option. */
int print_ast(const std::vector<Token>& tokens, const std::vector<ParseNode>& tree)
{
    Program program;
    if (!citu_build_ast(tokens.data(), tree, program)) {
        return 1;
    }
    citu_print_ast(program, std::cout);
    return std::cout ? 0 : 1;
}

/* Temporary switch while the AST-based semantic analyzer replaces the
   parse-tree-based one: set the environment variable CITU_NEW_SEMA=1. */
bool use_new_semantic()
{
    const char* value = std::getenv("CITU_NEW_SEMA");
    return value != nullptr && std::string_view(value) == "1";
}

/* Builds the AST and runs the AST-based semantic analyzer. */
int check_with_ast(const std::vector<Token>& tokens, const std::vector<ParseNode>& tree, bool trace)
{
    Program program;
    if (!citu_build_ast(tokens.data(), tree, program)) {
        return 1;
    }
    SymbolTable symbols;
    const std::size_t errors = citu_check_program(program, symbols);
    if (errors != 0) {
        std::cerr << "Semantic analysis failed with " << errors << " error(s).\n";
        return 1;
    }
    if (trace) {
        citu_print_symbol_table(symbols, std::cout);
    }
    std::cout << "Semantic analysis passed.\n";
    return std::cout ? 0 : 1;
}

/* Runs each stage in order and stops at the first stage that fails. */
int run_compiler(const Options& options)
{
    std::string source;
    std::vector<Token> tokens;
    if (!read_source_file(options.source_path, source) || !citu_lex(source, tokens)) {
        return 1;
    }

    const bool trace = options.mode.empty();
    std::vector<ParseNode> tree;
    if (citu_parse(tokens.data(), tokens.size(), trace, &tree) != 0) {
        return 1;
    }
    if (options.mode == "--ast") {
        return print_ast(tokens, tree);
    }
    const int checked = use_new_semantic() ? check_with_ast(tokens, tree, trace)
                                           : citu_analyze(tokens.data(), tree, trace);
    if (checked != 0) {
        return 1;
    }
    if (options.mode == "--codegen") {
        return citu_generate(tokens.data(), tree, options.source_path);
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv)
{
    Options options;
    if (!parse_arguments(argc, argv, options)) {
        return 1;
    }
    return run_compiler(options);
}
