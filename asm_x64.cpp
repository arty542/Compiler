#include "asm_x64.h"

#include <string>

namespace {

/* The assembly label of the memory that holds a variable or temporary. */
std::string storage_name(const Operand& operand)
{
    if (operand.kind == OperandKind::Temporary) {
        return "citu_" + operand.name.substr(1);
    }
    return "citu_var_" + operand.name;
}

void load(std::ostream& output, const Operand& operand, const char* reg)
{
    output << "    mov " << reg << ", ";
    if (operand.kind == OperandKind::Constant) {
        output << operand.name;
    } else {
        output << "WORD PTR [rip + " << storage_name(operand) << ']';
    }
    output << '\n';
}

/* Every variable and temporary gets a zero-initialized 16-bit slot. */
void write_data(std::ostream& output, const TacProgram& tac)
{
    output << ".data\n";
    for (const TacInstr& instr : tac.code) {
        if (instr.op == TacOp::Copy) {
            continue;
        }
        const std::string name = storage_name(instr.dest);
        if (instr.op == TacOp::Declare) {
            output << ".globl " << name << '\n';
        }
        output << ".balign 2\n" << name << ":\n    .word 0\n";
    }
}

void write_code(std::ostream& output, const TacProgram& tac)
{
    output << ".text\n.globl main\nmain:\n";
    for (const TacInstr& instr : tac.code) {
        if (instr.op == TacOp::Declare) {
            continue;
        }
        load(output, instr.left, "ax");
        if (instr.op == TacOp::Add) {
            load(output, instr.right, "dx");
            output << "    add ax, dx\n";
        }
        output << "    mov WORD PTR [rip + " << storage_name(instr.dest) << "], ax\n";
    }
    output << "    xor eax, eax\n    ret\n";
}

}  // namespace

void citu_write_assembly(const TacProgram& tac, std::ostream& output)
{
    output << ".intel_syntax noprefix\n";
    write_data(output, tac);
    write_code(output, tac);
}
