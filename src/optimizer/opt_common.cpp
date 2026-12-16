#include "optimizer/opt_common.h"

#include "common/types.h"

#include <string>

bool writes_value(const TacInstr& instr)
{
    return instr.op == TacOp::Copy || instr.op == TacOp::Convert || instr.op == TacOp::Add;
}

std::vector<Operand*> read_operands(TacInstr& instr)
{
    switch (instr.op) {
        case TacOp::Copy:
        case TacOp::Convert: return {&instr.left};
        case TacOp::Add:
        case TacOp::IfGoto: return {&instr.left, &instr.right};
        default: return {};
    }
}

std::vector<const Operand*> read_operands(const TacInstr& instr)
{
    std::vector<const Operand*> result;
    for (Operand* operand : read_operands(const_cast<TacInstr&>(instr))) {
        result.push_back(operand);
    }
    return result;
}

bool is_constant(const Operand& operand)
{
    return operand.kind == OperandKind::Constant;
}

Operand fold_add(const Operand& left, const Operand& right, Symbol type)
{
    std::string sum;
    if (type == REAL) {
        sum = real_spelling(std::stod(left.name) + std::stod(right.name));
    } else {
        sum = std::to_string(wrap_integer(std::stoll(left.name) + std::stoll(right.name), type));
    }
    return {OperandKind::Constant, sum, type};
}

Operand fold_convert(const Operand& constant, Symbol type)
{
    if (type == REAL && constant.type != REAL) {
        return {OperandKind::Constant, real_spelling(static_cast<double>(std::stoll(constant.name))), type};
    }
    return {OperandKind::Constant, constant.name, type};
}

bool fold_compare(Relation relation, const Operand& left, const Operand& right)
{
    const double a = std::stod(left.name);  // Every Citu constant fits a double exactly.
    const double b = std::stod(right.name);
    switch (relation) {
        case Relation::Less: return a < b;
        case Relation::GreaterEqual: return a >= b;
        case Relation::Equal: return a == b;
        case Relation::NotEqual: return a != b;
    }
    return false;
}

void remove_marked(TacProgram& tac, const std::vector<bool>& dead)
{
    std::vector<TacInstr> kept;
    for (std::size_t i = 0; i < tac.code.size(); ++i) {
        if (!dead[i]) {
            kept.push_back(tac.code[i]);
        }
    }
    tac.code = std::move(kept);
}
