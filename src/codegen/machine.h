#ifndef CITU_MACHINE_H
#define CITU_MACHINE_H

/*
 * x86-64 machine instructions as data. Instruction selection (isel.cpp)
 * turns TAC into a MachineProgram; asm_print.cpp prints it as GNU assembly.
 * Keeping instructions as data, instead of writing text straight away, lets
 * a later stage encode the same list into machine-code bytes.
 */

#include "codegen/codegen.h"
#include "codegen/tac.h"

#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

/* A is the rax family (al, ax, eax, rax) and D the rdx family. */
enum class Reg { A, D, Xmm0, Xmm1 };

enum class MKind { None, Register, Immediate, Memory, Label };

struct MOperand {
    MKind kind = MKind::None;
    Reg reg = Reg::A;
    int size = 0;           // Size in bytes: 1, 2, 4 or 8.
    std::int64_t value = 0; // Immediate: the number.
    std::string symbol;     // Memory: the data label. Label: the code label.
};

enum class MOp {
    Mov, Movsx, Movzx, Add, Cmp, Xor, Jmp, Jcc, Label, Ret,
    Movsd, Addsd, Ucomisd, Cvtsi2sd,
};

/* Condition of a conditional jump: signed (L, GE), unsigned (B, AE), equality. */
enum class Cond { L, GE, B, AE, E, NE };

struct MachineInstr {
    MOp op = MOp::Ret;
    MOperand dst;
    MOperand src;
    Cond cond = Cond::E;  // Jcc only.
};

/* One zero-initialized or constant slot in the .data section. */
struct DataItem {
    std::string name;
    int size = 2;
    bool global = false;
    bool real = false;        // Holds a double.
    std::string initial = "0";
};

/* One declared variable, listed in the citu_variables table so the runtime
   can print its final value. */
struct VariableEntry {
    std::string name;     // TAC name, such as x_1.
    std::string type;     // Citu type name, such as int16.
    std::string storage;  // Data label, such as citu_var_x_1.
};

struct MachineProgram {
    std::vector<DataItem> data;
    std::vector<VariableEntry> variables;
    std::vector<MachineInstr> code;  // The body of citu_main, ending with ret.
};

MachineProgram citu_select_instructions(const TacProgram& tac, const CodegenOptions& options);

void citu_print_assembly(const MachineProgram& program, std::ostream& output);

#endif
