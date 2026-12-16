#include "codegen/machine.h"

#include <string>

namespace {

const char* register_name(Reg reg, int size)
{
    static const char* const a[] = {"al", "ax", "eax", "rax"};
    static const char* const d[] = {"dl", "dx", "edx", "rdx"};
    switch (reg) {
        case Reg::Xmm0: return "xmm0";
        case Reg::Xmm1: return "xmm1";
        default: break;
    }
    const int index = size == 1 ? 0 : size == 2 ? 1 : size == 4 ? 2 : 3;
    return reg == Reg::A ? a[index] : d[index];
}

const char* size_keyword(int size)
{
    switch (size) {
        case 1: return "BYTE";
        case 2: return "WORD";
        case 4: return "DWORD";
        default: return "QWORD";
    }
}

std::string operand_text(const MOperand& operand)
{
    switch (operand.kind) {
        case MKind::Register: return register_name(operand.reg, operand.size);
        case MKind::Immediate: return std::to_string(operand.value);
        case MKind::Memory:
            return std::string(size_keyword(operand.size)) + " PTR [rip + " + operand.symbol + "]";
        case MKind::Label: return operand.symbol;
        case MKind::None: break;
    }
    return "";
}

const char* mnemonic(const MachineInstr& instr)
{
    static const char* const jumps[] = {"jl", "jge", "jb", "jae", "je", "jne"};
    switch (instr.op) {
        case MOp::Mov: return "mov";
        case MOp::Movsx: return instr.src.size == 4 ? "movsxd" : "movsx";
        case MOp::Movzx: return "movzx";
        case MOp::Add: return "add";
        case MOp::Cmp: return "cmp";
        case MOp::Xor: return "xor";
        case MOp::Jmp: return "jmp";
        case MOp::Jcc: return jumps[static_cast<int>(instr.cond)];
        case MOp::Ret: return "ret";
        case MOp::Movsd: return "movsd";
        case MOp::Addsd: return "addsd";
        case MOp::Ucomisd: return "ucomisd";
        case MOp::Cvtsi2sd: return "cvtsi2sd";
        case MOp::Label: break;
    }
    return "";
}

void print_instruction(const MachineInstr& instr, std::ostream& output)
{
    if (instr.op == MOp::Label) {
        output << instr.dst.symbol << ":\n";
        return;
    }
    output << "    " << mnemonic(instr);
    if (instr.dst.kind != MKind::None) {
        output << ' ' << operand_text(instr.dst);
    }
    if (instr.src.kind != MKind::None) {
        output << ", " << operand_text(instr.src);
    }
    output << '\n';
}

const char* data_directive(const DataItem& item)
{
    if (item.real) {
        return ".double";
    }
    switch (item.size) {
        case 1: return ".byte";
        case 2: return ".word";
        case 4: return ".long";
        default: return ".quad";
    }
}

void print_data(const DataItem& item, std::ostream& output)
{
    if (item.global) {
        output << ".globl " << item.name << '\n';
    }
    output << ".balign " << item.size << '\n'
           << item.name << ":\n    " << data_directive(item) << ' ' << item.initial << '\n';
}

/* The table the runtime reads after citu_main returns:
     citu_variables:      one entry per variable: name, type name, address
     citu_variable_count: the number of entries                              */
void print_variable_table(const MachineProgram& program, std::ostream& output)
{
    output << ".balign 8\n.globl citu_variables\ncitu_variables:\n";
    for (std::size_t i = 0; i < program.variables.size(); ++i) {
        const VariableEntry& variable = program.variables[i];
        output << "    .quad citu_name_" << i + 1 << "\n    .quad citu_type_" << variable.type
               << "\n    .quad " << variable.storage << '\n';
    }
    output << ".balign 4\n.globl citu_variable_count\ncitu_variable_count:\n    .long "
           << program.variables.size() << '\n';
    for (std::size_t i = 0; i < program.variables.size(); ++i) {
        output << "citu_name_" << i + 1 << ":\n    .asciz \"" << program.variables[i].name << "\"\n";
    }
    for (int type = INT16; type <= CHAR; ++type) {
        output << "citu_type_" << citu_symbol_names[type] << ":\n    .asciz \"" << citu_symbol_names[type] << "\"\n";
    }
}

}  // namespace

void citu_print_assembly(const MachineProgram& program, std::ostream& output)
{
    output << ".intel_syntax noprefix\n.data\n";
    for (const DataItem& item : program.data) {
        print_data(item, output);
    }
    print_variable_table(program, output);
    output << ".text\n.globl citu_main\ncitu_main:\n";
    for (const MachineInstr& instr : program.code) {
        print_instruction(instr, output);
    }
}
