#ifndef CITU_SEMANTIC_H
#define CITU_SEMANTIC_H

#include "ast/ast.h"

#include <cstddef>
#include <ostream>
#include <string>
#include <vector>

/* One declared variable. Its position in SymbolTable::variables is its
   declaration id, which the AST stores in Stmt::declaration and Expr::declaration. */
struct VariableInfo {
    std::string name;
    Symbol type = SYMBOLS;
    std::size_t scope_depth = 0;  // 1 for the main block, 2 for a block inside it, ...
    SourcePos pos;
};

struct SymbolTable {
    std::vector<VariableInfo> variables;
};

/* Checks that the program makes sense, reports each problem on stderr, links
   every variable use to its declaration and fills in the symbol table.
   Returns the number of errors found. */
std::size_t citu_check_program(Program& program, SymbolTable& symbols);

void citu_print_symbol_table(const SymbolTable& symbols, std::ostream& output);

#endif
