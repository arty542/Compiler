#include "machine.h"

#include <set>
#include <string>
#include <utility>

namespace {

int size_of(Symbol type)
{
    switch (type) {
        case CHAR: return 1;
        case INT16:
        case UINT16: return 2;
        case INT32:
        case UINT32: return 4;
        default: return 8;
    }
}

MOperand reg(Reg r, int size)
{
    MOperand operand;
    operand.kind = MKind::Register;
    operand.reg = r;
    operand.size = size;
    return operand;
}

MOperand immediate(std::int64_t value, int size)
{
    MOperand operand;
    operand.kind = MKind::Immediate;
    operand.value = value;
    operand.size = size;
    return operand;
}

MOperand memory(const std::string& symbol, int size)
{
    MOperand operand;
    operand.kind = MKind::Memory;
    operand.symbol = symbol;
    operand.size = size;
    return operand;
}

/* The data label that holds a variable (citu_var_x_1) or temporary (citu_t1). */
std::string storage_name(const Operand& operand)
{
    if (operand.kind == OperandKind::Temporary) {
        return "citu_" + operand.name.substr(1);
    }
    return "citu_var_" + operand.name;
}

class Selector {
public:
    explicit Selector(const CodegenOptions& options)
        : options_(options)
    {
    }

    MachineProgram run(const TacProgram& tac)
    {
        for (const TacInstr& instr : tac.code) {
            select(instr);
        }
        emit(MOp::Xor, reg(Reg::A, 4), reg(Reg::A, 4));
        emit(MOp::Ret);
        return std::move(program_);
    }

private:
    const CodegenOptions& options_;
    MachineProgram program_;
    std::set<std::string> allocated_;

    void emit(MOp op, const MOperand& dst = {}, const MOperand& src = {})
    {
        program_.code.push_back({op, dst, src, Cond::E});
    }

    /* Gives a variable or temporary its zero-initialized data slot once. */
    MOperand storage(const Operand& operand)
    {
        const std::string name = storage_name(operand);
        const int size = size_of(operand.type);
        if (allocated_.insert(name).second) {
            DataItem item;
            item.name = name;
            item.size = size;
            item.global = operand.kind == OperandKind::Variable;
            item.real = operand.type == REAL;
            program_.data.push_back(item);
        }
        return memory(name, size);
    }

    /* The operand as an immediate number or as memory. */
    MOperand source(const Operand& operand)
    {
        if (operand.kind == OperandKind::Constant) {
            return immediate(std::stoll(operand.name), size_of(operand.type));
        }
        return storage(operand);
    }

    void load(Reg r, const Operand& operand)
    {
        emit(MOp::Mov, reg(r, size_of(operand.type)), source(operand));
    }

    void store(const Operand& operand, Reg r)
    {
        const MOperand slot = storage(operand);
        emit(MOp::Mov, slot, reg(r, slot.size));
    }

    static bool is_signed(Symbol type)
    {
        return type == INT16 || type == INT32;
    }

    /* dest = (wider type) src: movsx keeps the sign, movzx fills with zeros. */
    void convert(const Operand& dest, const Operand& src)
    {
        const int size = size_of(dest.type);
        emit(is_signed(src.type) ? MOp::Movsx : MOp::Movzx, reg(Reg::A, size), storage(src));
        store(dest, Reg::A);
    }

    void select(const TacInstr& instr)
    {
        switch (instr.op) {
            case TacOp::Declare:
                storage(instr.dest);
                break;
            case TacOp::Copy:
                load(Reg::A, instr.left);
                store(instr.dest, Reg::A);
                break;
            case TacOp::Convert:
                storage(instr.dest);
                convert(instr.dest, instr.left);
                break;
            case TacOp::Add:
                storage(instr.dest);
                load(Reg::A, instr.left);
                load(Reg::D, instr.right);
                emit(MOp::Add, reg(Reg::A, size_of(instr.dest.type)), reg(Reg::D, size_of(instr.dest.type)));
                store(instr.dest, Reg::A);
                break;
        }
    }
};

}  // namespace

MachineProgram citu_select_instructions(const TacProgram& tac, const CodegenOptions& options)
{
    Selector selector(options);
    return selector.run(tac);
}
