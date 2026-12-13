#include "tac.h"

namespace {

void print_instruction(const TacInstr& instr, std::ostream& output)
{
    switch (instr.op) {
        case TacOp::Declare:
            output << "var " << instr.dest.name << " : " << citu_symbol_names[instr.dest.type];
            break;
        case TacOp::Copy:
            output << instr.dest.name << " = " << instr.left.name;
            break;
        case TacOp::Convert:
            output << instr.dest.name << " = (" << citu_symbol_names[instr.dest.type] << ") " << instr.left.name;
            break;
        case TacOp::Add:
            output << instr.dest.name << " = " << instr.left.name << " + " << instr.right.name;
            break;
    }
    output << '\n';
}

}  // namespace

void citu_print_tac(const TacProgram& tac, std::ostream& output)
{
    for (const TacInstr& instr : tac.code) {
        print_instruction(instr, output);
    }
}
