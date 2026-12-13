#ifndef CITU_CODEGEN_H
#define CITU_CODEGEN_H

#include "ast.h"
#include "semantic.h"

#include <string>

struct CodegenOptions {
    int optimization_level = 0;  // 0: plain code (Code Gen 1 style). 1: Code Gen 2 improvements.
};

/* Generates three-address code (TAC) and x86-64 assembly for a checked
   program and writes them to <source_path>.tac and <source_path>.s.
   Returns 0 on success. */
int citu_generate(const Program& program, const SymbolTable& symbols, const std::string& source_path,
                  const CodegenOptions& options);

#endif
