#ifndef CITU_TAC_H
#define CITU_TAC_H

/*
 * Three-address code (TAC): a simple list of instructions in which every
 * instruction does at most one operation, such as "%t1 = x_1 + 1".
 * The TAC generator produces it from the checked AST and the assembly
 * writer turns it into x86-64 assembly.
 */

#include "ast/ast.h"
#include "codegen/codegen.h"
#include "semantic/semantic.h"

#include <ostream>
#include <string>
#include <vector>

enum class OperandKind { None, Variable, Temporary, Constant };

struct Operand {
    OperandKind kind = OperandKind::None;
    std::string name;      // Variable: x_1. Temporary: %t1. Constant: its decimal spelling.
    Symbol type = SYMBOLS; // The Citu type of the value, such as INT16.
};

enum class TacOp {
    Declare,  // var dest : type
    Copy,     // dest = left
    Convert,  // dest = (type) left, widening left to dest's type
    Add,      // dest = left + right
    Label,    // label:
    Goto,     // goto label
    IfGoto,   // if left relation right goto label
};

enum class Relation { Less, GreaterEqual, Equal, NotEqual };

struct TacInstr {
    TacOp op = TacOp::Declare;
    Operand dest;
    Operand left;
    Operand right;
    std::string label;                   // Label, Goto, IfGoto.
    Relation relation = Relation::Less;  // IfGoto.
};

struct TacProgram {
    std::vector<TacInstr> code;
};

/* Builds TAC for a checked program. Returns true; the result is kept as a
   bool so that later limits can be reported as errors. */
bool citu_generate_tac(const Program& program, const SymbolTable& symbols, const CodegenOptions& options,
                       TacProgram& tac);

/* Writes TAC in its text form, one instruction per line. */
void citu_print_tac(const TacProgram& tac, std::ostream& output);

#endif
