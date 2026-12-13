#include "machine.h"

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

}  // namespace

void citu_print_assembly(const MachineProgram& program, std::ostream& output)
{
    output << ".intel_syntax noprefix\n.data\n";
    for (const DataItem& item : program.data) {
        print_data(item, output);
    }
    output << ".text\n.globl main\nmain:\n";
    for (const MachineInstr& instr : program.code) {
        print_instruction(instr, output);
    }
}
