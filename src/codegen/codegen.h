#ifndef CITU_CODEGEN_H
#define CITU_CODEGEN_H

#include "ast/ast.h"
#include "semantic/semantic.h"

#include <string>

struct CodegenOptions {
    int optimization_level = 1;  // 0: plain code (Code Gen 1 style). 1: Code Gen 2 improvements.
                                 // 2: also runs the optimizer (Optimizer 1 and 2) on the TAC.
};

struct TacProgram;

/* Builds the TAC for a checked program and, at -O2, optimizes it. */
bool citu_build_tac(const Program& program, const SymbolTable& symbols, const CodegenOptions& options,
                    TacProgram& tac);

/* Generates three-address code (TAC) and x86-64 assembly for a checked
   program and writes them to <source_path>.tac and <source_path>.s.
   Returns 0 on success. */
int citu_generate(const Program& program, const SymbolTable& symbols, const std::string& source_path,
                  const CodegenOptions& options);

#endif
