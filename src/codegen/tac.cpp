#include "codegen/tac.h"

namespace {

const char* relation_text(Relation relation)
{
    switch (relation) {
        case Relation::Less: return "<";
        case Relation::GreaterEqual: return ">=";
        case Relation::Equal: return "=";
        case Relation::NotEqual: return "!=";
    }
    return "?";
}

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
        case TacOp::Label:
            output << instr.label << ':';
            break;
        case TacOp::Goto:
            output << "goto " << instr.label;
            break;
        case TacOp::IfGoto:
            output << "if " << instr.left.name << ' ' << relation_text(instr.relation) << ' '
                   << instr.right.name << " goto " << instr.label;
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
