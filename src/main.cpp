#include "ast/ast.h"
#include "common/citu.h"
#include "codegen/codegen.h"
#include "linker/linker.h"
#include "semantic/semantic.h"
#include "codegen/tac.h"
#include "optimizer/tac_blocks.h"
#include "codegen/tac_run.h"


#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

enum class Mode { Trace, Check, Ast, Codegen, RunTac, Blocks, Executable, Object, Link };

struct Options {
    const char* source_path = nullptr;
    Mode mode = Mode::Trace;  // No mode option: print the full parser trace.
    bool mode_given = false;
    int optimization_level = 1;  // Code Gen 2 by default; -O0 gives plain code.
    std::string output_path;     // -o: the executable to create.
    std::vector<std::string> link_inputs;  // File names: one source, or the objects for --link.
};

bool print_usage()
{
    std::cerr << "Usage: citu <source.citu> [--check|--ast|--codegen|--run-tac|--blocks|-c|-o program.exe]"
                 " [-O0|-O1|-O2]\n"
                 "       citu --link <object.o>... -o program.exe\n";
    return false;
}

/* Handles one option such as --check or -O1. Returns false if it is unknown
   or if a second mode is given. */
bool apply_option(std::string_view option, Options& options)
{
    if (option == "-O0" || option == "-O1" || option == "-O2") {
        options.optimization_level = option[2] - '0';
        return true;
    }
    Mode mode;
    if (option == "--check") {
        mode = Mode::Check;
    } else if (option == "--ast") {
        mode = Mode::Ast;
    } else if (option == "--codegen") {
        mode = Mode::Codegen;
    } else if (option == "--run-tac") {
        mode = Mode::RunTac;
    } else if (option == "--blocks") {
        mode = Mode::Blocks;
    } else if (option == "-c") {
        mode = Mode::Object;
    } else if (option == "--link") {
        mode = Mode::Link;
    } else {
        return false;
    }
    if (options.mode_given) {
        return false;
    }
    options.mode = mode;
    options.mode_given = true;
    return true;
}

/* -o names the executable. Without another mode it means: compile, then link. */
bool finish_options(Options& options)
{
    if (options.mode == Mode::Link) {
        return !options.link_inputs.empty() && !options.output_path.empty();
    }
    if (options.link_inputs.size() != 1) {
        return false;
    }
    options.source_path = options.link_inputs[0].c_str();
    if (!options.output_path.empty() && options.mode_given) {
        return false;
    }
    if (!options.output_path.empty()) {
        options.mode = Mode::Executable;
    }
    return true;
}

/* Reads the file names and the options, in any order. */
bool parse_arguments(int argc, char** argv, Options& options)
{
    for (int i = 1; i < argc; ++i) {
        const std::string_view argument = argv[i];
        if (argument == "-o") {
            if (i + 1 >= argc) {
                return print_usage();
            }
            options.output_path = argv[++i];
        } else if (!argument.empty() && argument[0] == '-') {
            if (!apply_option(argument, options)) {
                return print_usage();
            }
        } else {
            options.link_inputs.push_back(argv[i]);
        }
    }
    return finish_options(options) || print_usage();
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

/* Builds the AST and runs the semantic analyzer on it. */
bool analyze_program(const std::vector<Token>& tokens, const std::vector<ParseNode>& tree,
                     bool trace, Program& program, SymbolTable& symbols)
{
    if (!citu_build_ast(tokens.data(), tree, program)) {
        return false;
    }
    const std::size_t errors = citu_check_program(program, symbols);
    if (errors != 0) {
        std::cerr << "Semantic analysis failed with " << errors << " error(s).\n";
        return false;
    }
    if (trace) {
        citu_print_symbol_table(symbols, std::cout);
    }
    std::cout << "Semantic analysis passed.\n";
    return static_cast<bool>(std::cout);
}

/* Runs each stage in order and stops at the first stage that fails. */
int run_compiler(const Options& options)
{
    if (options.mode == Mode::Link) {
        return citu_link_executable(options.link_inputs, options.output_path);
    }
    std::string source;
    std::vector<Token> tokens;
    if (!read_source_file(options.source_path, source) || !citu_lex(source, tokens)) {
        return 1;
    }

    const bool trace = options.mode == Mode::Trace;
    std::vector<ParseNode> tree;
    if (citu_parse(tokens.data(), tokens.size(), trace, &tree) != 0) {
        return 1;
    }
    if (options.mode == Mode::Ast) {
        return print_ast(tokens, tree);
    }
    Program program;
    SymbolTable symbols;
    if (!analyze_program(tokens, tree, trace, program, symbols)) {
        return 1;
    }
    CodegenOptions codegen;
    codegen.optimization_level = options.optimization_level;
    if (options.mode == Mode::Codegen) {
        return citu_generate(program, symbols, options.source_path, codegen);
    }
    if (options.mode == Mode::Executable || options.mode == Mode::Object) {
        if (citu_generate(program, symbols, options.source_path, codegen) != 0) {
            return 1;
        }
        const std::string assembly = std::string(options.source_path) + ".s";
        if (options.mode == Mode::Object) {
            return citu_assemble_object(assembly, std::string(options.source_path) + ".o");
        }
        return citu_link_executable({assembly}, options.output_path);
    }
    if (options.mode == Mode::RunTac || options.mode == Mode::Blocks) {
        TacProgram tac;
        if (!citu_build_tac(program, symbols, codegen, tac)) {
            return 1;
        }
        if (options.mode == Mode::Blocks) {
            citu_print_blocks(tac, std::cout);
            return std::cout ? 0 : 1;
        }
        return citu_run_tac(tac, std::cout);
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
