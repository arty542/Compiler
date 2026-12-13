#include "opt_local.h"

#include "opt_common.h"
#include "tac_blocks.h"

#include <iterator>
#include <map>
#include <string>

namespace {

/* Replaces an operand by its known constant value, if there is one. */
bool substitute(Operand& operand, const std::map<std::string, Operand>& known)
{
    const auto entry = known.find(operand.name);
    if (is_constant(operand) || entry == known.end()) {
        return false;
    }
    operand = entry->second;
    return true;
}

/* Turns an addition or conversion of constants into a copy of the result. */
bool fold(TacInstr& instr)
{
    if (instr.op == TacOp::Add && is_constant(instr.left) && is_constant(instr.right)) {
        instr.left = fold_add(instr.left, instr.right, instr.dest.type);
    } else if (instr.op == TacOp::Convert && is_constant(instr.left)) {
        instr.left = fold_convert(instr.left, instr.dest.type);
    } else {
        return false;
    }
    instr.op = TacOp::Copy;
    instr.right = {};
    return true;
}

bool propagate_in_block(TacProgram& tac, const BasicBlock& block)
{
    bool changed = false;
    std::map<std::string, Operand> known;  // Variable or temporary -> its constant value.
    for (std::size_t i = block.begin; i < block.end; ++i) {
        TacInstr& instr = tac.code[i];
        for (Operand* operand : read_operands(instr)) {
            changed |= substitute(*operand, known);
        }
        changed |= fold(instr);
        if (!writes_value(instr)) {
            continue;
        }
        if (instr.op == TacOp::Copy && is_constant(instr.left)) {
            known[instr.dest.name] = instr.left;
        } else {
            known.erase(instr.dest.name);
        }
    }
    return changed;
}

/* Forgets every copy that involves `name`, because `name` was just written. */
void forget_copies_of(std::map<std::string, Operand>& copies, const std::string& name)
{
    copies.erase(name);
    for (auto entry = copies.begin(); entry != copies.end();) {
        entry = entry->second.name == name ? copies.erase(entry) : std::next(entry);
    }
}

bool copy_propagate_in_block(TacProgram& tac, const BasicBlock& block)
{
    bool changed = false;
    std::map<std::string, Operand> copies;  // t -> x after "t = x".
    for (std::size_t i = block.begin; i < block.end; ++i) {
        TacInstr& instr = tac.code[i];
        for (Operand* operand : read_operands(instr)) {
            const auto entry = copies.find(operand->name);
            if (!is_constant(*operand) && entry != copies.end()) {
                *operand = entry->second;
                changed = true;
            }
        }
        if (!writes_value(instr)) {
            continue;
        }
        forget_copies_of(copies, instr.dest.name);
        if (instr.op == TacOp::Copy && !is_constant(instr.left) && instr.left.name != instr.dest.name) {
            copies[instr.dest.name] = instr.left;
        }
    }
    return changed;
}

}  // namespace

bool citu_propagate_constants(TacProgram& tac)
{
    bool changed = false;
    for (const BasicBlock& block : citu_basic_blocks(tac)) {
        changed |= propagate_in_block(tac, block);
    }
    return changed;
}

bool citu_propagate_copies(TacProgram& tac)
{
    bool changed = false;
    for (const BasicBlock& block : citu_basic_blocks(tac)) {
        changed |= copy_propagate_in_block(tac, block);
    }
    return changed;
}
