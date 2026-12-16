#include "codegen/machine.h"

#include <map>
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
        count_uses(tac);
        for (std::size_t i = 0; i < tac.code.size(); ++i) {
            next_ = i + 1 < tac.code.size() ? &tac.code[i + 1] : nullptr;
            select(tac.code[i]);
        }
        emit(MOp::Xor, reg(Reg::A, 4), reg(Reg::A, 4));
        emit(MOp::Ret);
        return std::move(program_);
    }

private:
    const CodegenOptions& options_;
    MachineProgram program_;
    std::set<std::string> allocated_;
    std::map<std::string, std::string> real_constants_;  // Spelling -> data label.
    std::map<std::string, int> uses_;  // How often each temporary is read.
    const TacInstr* next_ = nullptr;   // The TAC instruction after the current one.
    std::string in_a_;                 // -O1: the operand whose value A (rax or xmm0) holds.

    void count_uses(const TacProgram& tac)
    {
        for (const TacInstr& instr : tac.code) {
            ++uses_[instr.left.name];
            ++uses_[instr.right.name];
        }
    }

    bool in_a(const Operand& operand) const
    {
        return optimizing() && operand.kind != OperandKind::Constant && operand.name == in_a_;
    }

    /* -O1: a temporary read only once, by the next instruction, as the value
       that instruction loads into A, never needs to be stored. */
    bool keep_in_register(const Operand& dest) const
    {
        if (!optimizing() || dest.kind != OperandKind::Temporary || uses_.at(dest.name) != 1 || next_ == nullptr) {
            return false;
        }
        if (next_->left.name == dest.name) {
            return true;
        }
        return next_->op == TacOp::Add && next_->right.name == dest.name;  // add() swaps it to the left.
    }

    /* Stores the result in A to `dest`, unless it can stay in the register. */
    void finish(const Operand& dest)
    {
        if (!keep_in_register(dest)) {
            store(dest, Reg::A);
        }
        in_a_ = dest.name;
    }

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

    /* A real number written in the program lives in a data slot, such as citu_r1,
       because x86-64 has no instruction that loads a double immediate. */
    MOperand real_constant(const std::string& spelling)
    {
        auto entry = real_constants_.find(spelling);
        if (entry == real_constants_.end()) {
            const std::string name = "citu_r" + std::to_string(real_constants_.size() + 1);
            entry = real_constants_.emplace(spelling, name).first;
            DataItem item;
            item.name = name;
            item.size = 8;
            item.real = true;
            item.initial = spelling;
            program_.data.push_back(item);
        }
        return memory(entry->second, 8);
    }

    /* The operand as an immediate number or as memory. */
    MOperand source(const Operand& operand)
    {
        if (operand.kind == OperandKind::Constant && operand.type == REAL) {
            return real_constant(operand.name);
        }
        if (operand.kind == OperandKind::Constant) {
            return immediate(std::stoll(operand.name), size_of(operand.type));
        }
        return storage(operand);
    }

    /* Loads into A or D for integers; for reals A means xmm0 and D means xmm1. */
    void load(Reg r, const Operand& operand)
    {
        if (r == Reg::A) {
            if (in_a(operand)) {
                return;
            }
            in_a_ = operand.name;
        }
        if (operand.type == REAL) {
            emit(MOp::Movsd, reg(r == Reg::A ? Reg::Xmm0 : Reg::Xmm1, 8), source(operand));
        } else {
            emit(MOp::Mov, reg(r, size_of(operand.type)), source(operand));
        }
    }

    void store(const Operand& operand, Reg r)
    {
        const MOperand slot = storage(operand);
        if (operand.type == REAL) {
            emit(MOp::Movsd, slot, reg(r == Reg::A ? Reg::Xmm0 : Reg::Xmm1, 8));
        } else {
            emit(MOp::Mov, slot, reg(r, slot.size));
        }
    }

    static bool is_signed(Symbol type)
    {
        return type == INT16 || type == INT32;
    }

    /* Widens an integer into A at `size` bytes: movsx keeps the sign, movzx
       fills with zeros. A 32-bit mov also clears the upper half of rax. */
    void widen(const Operand& src, int size)
    {
        // A temporary kept in A is widened from the register itself (movsx eax, ax).
        const MOperand from = in_a(src) ? reg(Reg::A, size_of(src.type)) : storage(src);
        if (from.size == 4 && !is_signed(src.type)) {
            emit(MOp::Mov, reg(Reg::A, 4), from);
        } else {
            // Zero-extending into eax is enough for 64 bits; signed values need all of rax.
            const bool sign = is_signed(src.type);
            emit(sign ? MOp::Movsx : MOp::Movzx, reg(Reg::A, !sign && size == 8 ? 4 : size), from);
        }
    }

    /* dest = (wider type) src. A real is made from the 64-bit integer in rax. */
    void convert(const Operand& dest, const Operand& src)
    {
        if (!keep_in_register(dest)) {
            storage(dest);
        }
        if (dest.type != REAL) {
            widen(src, size_of(dest.type));
        } else {
            widen(src, 8);
            emit(MOp::Cvtsi2sd, reg(Reg::Xmm0, 8), reg(Reg::A, 8));
        }
        finish(dest);
    }

    static MOperand label(const std::string& name)
    {
        MOperand operand;
        operand.kind = MKind::Label;
        operand.symbol = ".L" + name.substr(1);  // TAC L1 -> local assembly label .L1
        return operand;
    }

    /* The jump condition for a TAC relation: signed integer types use jl/jge,
       unsigned ones and reals (compared with ucomisd) use jb/jae. */
    static Cond condition(Relation relation, Symbol type)
    {
        const bool below = !is_signed(type);
        switch (relation) {
            case Relation::Less: return below ? Cond::B : Cond::L;
            case Relation::GreaterEqual: return below ? Cond::AE : Cond::GE;
            case Relation::Equal: return Cond::E;
            case Relation::NotEqual: return Cond::NE;
        }
        return Cond::E;
    }

    bool optimizing() const
    {
        return options_.optimization_level >= 1;
    }

    /* -O1: an integer constant can go inside the instruction as an immediate. */
    bool use_immediate(const Operand& operand) const
    {
        return optimizing() && operand.kind == OperandKind::Constant && operand.type != REAL;
    }

    void compare_and_jump(const TacInstr& instr)
    {
        const Symbol type = instr.left.type;
        load(Reg::A, instr.left);
        if (type == REAL) {
            load(Reg::D, instr.right);
            emit(MOp::Ucomisd, reg(Reg::Xmm0, 8), reg(Reg::Xmm1, 8));
        } else {
            emit(MOp::Cmp, reg(Reg::A, size_of(type)), integer_operand(Reg::D, instr.right));
        }
        program_.code.push_back({MOp::Jcc, label(instr.label), {}, condition(instr.relation, type)});
    }

    /* The right-hand integer operand of add or cmp: an immediate at -O1, or
       the value loaded into register `r`. */
    MOperand integer_operand(Reg r, const Operand& operand)
    {
        if (use_immediate(operand)) {
            return source(operand);
        }
        load(r, operand);
        return reg(r, size_of(operand.type));
    }

    void copy(const Operand& dest, const Operand& src)
    {
        if (use_immediate(src)) {
            emit(MOp::Mov, storage(dest), source(src));  // mov WORD PTR [x], 5
            if (in_a_ == dest.name) {
                in_a_.clear();  // A no longer holds dest's current value.
            }
            return;
        }
        load(Reg::A, src);
        store(dest, Reg::A);
        in_a_ = dest.name;
    }

    /* Addition is commutative, so the operands may swap: the one already in A
       goes left, and at -O1 a constant goes right to become an immediate. */
    bool swap_operands(const TacInstr& instr) const
    {
        if (in_a(instr.right) && !in_a(instr.left)) {
            return true;
        }
        return !in_a(instr.left) && use_immediate(instr.left) && !use_immediate(instr.right);
    }

    void add(const TacInstr& instr)
    {
        if (!keep_in_register(instr.dest)) {
            storage(instr.dest);
        }
        const bool swap = swap_operands(instr);
        const Operand& left = swap ? instr.right : instr.left;
        const Operand& right = swap ? instr.left : instr.right;
        load(Reg::A, left);
        if (instr.dest.type == REAL) {
            load(Reg::D, right);
            emit(MOp::Addsd, reg(Reg::Xmm0, 8), reg(Reg::Xmm1, 8));
        } else {
            emit(MOp::Add, reg(Reg::A, size_of(instr.dest.type)), integer_operand(Reg::D, right));
        }
        finish(instr.dest);
    }

    void select(const TacInstr& instr)
    {
        switch (instr.op) {
            case TacOp::Declare:
                program_.variables.push_back(
                    {instr.dest.name, citu_symbol_names[instr.dest.type], storage(instr.dest).symbol});
                break;
            case TacOp::Copy:
                copy(instr.dest, instr.left);
                break;
            case TacOp::Convert:
                convert(instr.dest, instr.left);
                break;
            case TacOp::Add:
                add(instr);
                break;
            case TacOp::Label:  // Code can arrive here from elsewhere: forget what A holds.
                in_a_.clear();
                emit(MOp::Label, label(instr.label));
                break;
            case TacOp::Goto:
                emit(MOp::Jmp, label(instr.label));
                break;
            case TacOp::IfGoto:
                compare_and_jump(instr);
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
