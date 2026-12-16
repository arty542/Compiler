#include "optimizer/opt_local.h"

#include "optimizer/opt_common.h"
#include "optimizer/tac_blocks.h"

#include <iterator>
#include <map>
#include <string>
#include <vector>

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

/* A computed value that can be reused: which operation it was and where its
   result still is. */
struct Available {
    std::vector<std::string> operands;  // Names the value depends on.
    Operand holder;                     // Where the result is.
};

/* A key that is the same for equal computations; additions are commutative,
   so "a + b" and "b + a" share a key. */
std::string expression_key(const TacInstr& instr)
{
    const std::string type = citu_symbol_names[instr.dest.type];
    if (instr.op == TacOp::Convert) {
        return "convert " + type + " " + instr.left.name;
    }
    const bool ordered = instr.left.name < instr.right.name;
    const std::string& first = ordered ? instr.left.name : instr.right.name;
    const std::string& second = ordered ? instr.right.name : instr.left.name;
    return "add " + type + " " + first + " " + second;
}

/* Forgets every available value that used or held `name`. */
void forget_values_of(std::map<std::string, Available>& available, const std::string& name)
{
    for (auto entry = available.begin(); entry != available.end();) {
        const Available& value = entry->second;
        bool uses = value.holder.name == name;
        for (const std::string& operand : value.operands) {
            uses |= operand == name;
        }
        entry = uses ? available.erase(entry) : std::next(entry);
    }
}

bool reuse_in_block(TacProgram& tac, const BasicBlock& block)
{
    bool changed = false;
    std::map<std::string, Available> available;
    for (std::size_t i = block.begin; i < block.end; ++i) {
        TacInstr& instr = tac.code[i];
        if (!writes_value(instr)) {
            continue;
        }
        const bool computes = instr.op == TacOp::Add || instr.op == TacOp::Convert;
        const std::string key = computes ? expression_key(instr) : "";
        const auto entry = available.find(key);
        if (computes && entry != available.end() && entry->second.holder.name != instr.dest.name) {
            instr.op = TacOp::Copy;
            instr.left = entry->second.holder;
            instr.right = {};
            changed = true;
        }
        forget_values_of(available, instr.dest.name);
        const bool reads_dest = instr.left.name == instr.dest.name || instr.right.name == instr.dest.name;
        if (computes && instr.op != TacOp::Copy && !reads_dest) {
            available[key] = {{instr.left.name, instr.right.name}, instr.dest};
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

bool citu_reuse_expressions(TacProgram& tac)
{
    bool changed = false;
    for (const BasicBlock& block : citu_basic_blocks(tac)) {
        changed |= reuse_in_block(tac, block);
    }
    return changed;
}

bool citu_remove_unused_temporaries(TacProgram& tac)
{
    std::map<std::string, int> reads;
    for (const TacInstr& instr : tac.code) {
        for (const Operand* operand : read_operands(instr)) {
            ++reads[operand->name];
        }
    }
    std::vector<bool> dead(tac.code.size(), false);
    bool changed = false;
    for (std::size_t i = 0; i < tac.code.size(); ++i) {
        const TacInstr& instr = tac.code[i];
        const bool unused = instr.dest.kind == OperandKind::Temporary && reads[instr.dest.name] == 0;
        const bool self_copy = instr.op == TacOp::Copy && instr.left.name == instr.dest.name;
        if (writes_value(instr) && (unused || self_copy)) {
            dead[i] = true;
            changed = true;
        }
    }
    remove_marked(tac, dead);
    return changed;
}
