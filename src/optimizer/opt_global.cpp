#include "optimizer/opt_global.h"

#include "optimizer/opt_common.h"
#include "optimizer/tac_blocks.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace {

bool is_jump(const TacInstr& instr)
{
    return instr.op == TacOp::Goto || instr.op == TacOp::IfGoto;
}

/* "if 4 >= 5 goto L" never jumps and is deleted; "if 4 < 5 goto L" always
   jumps and becomes "goto L". */
bool decide_constant_conditions(TacProgram& tac)
{
    bool changed = false;
    std::vector<bool> dead(tac.code.size(), false);
    for (std::size_t i = 0; i < tac.code.size(); ++i) {
        TacInstr& instr = tac.code[i];
        if (instr.op != TacOp::IfGoto || !is_constant(instr.left) || !is_constant(instr.right)) {
            continue;
        }
        if (fold_compare(instr.relation, instr.left, instr.right)) {
            instr.op = TacOp::Goto;
            instr.left = {};
            instr.right = {};
        } else {
            dead[i] = true;
        }
        changed = true;
    }
    remove_marked(tac, dead);
    return changed;
}

/* Whether the labels right after instruction i include `label`, so jumping
   there is the same as just carrying on. */
bool label_follows(const TacProgram& tac, std::size_t i, const std::string& label)
{
    for (std::size_t j = i + 1; j < tac.code.size() && tac.code[j].op == TacOp::Label; ++j) {
        if (tac.code[j].label == label) {
            return true;
        }
    }
    return false;
}

/* Removes jumps to the next line and the code after a goto up to the next
   label, which nothing can reach. Declarations are kept: they name the
   variables of the program even when their code is removed. */
bool remove_useless_code(TacProgram& tac)
{
    bool changed = false;
    std::vector<bool> dead(tac.code.size(), false);
    bool unreachable = false;
    for (std::size_t i = 0; i < tac.code.size(); ++i) {
        const TacInstr& instr = tac.code[i];
        if (instr.op == TacOp::Label) {
            unreachable = false;
        } else if (unreachable && instr.op != TacOp::Declare) {
            dead[i] = true;
            changed = true;
            continue;
        }
        if (is_jump(instr) && label_follows(tac, i, instr.label)) {
            dead[i] = true;
            changed = true;
        } else if (instr.op == TacOp::Goto) {
            unreachable = true;
        }
    }
    remove_marked(tac, dead);
    return changed;
}

/* "goto L1" where L1 is followed by "goto L2" becomes "goto L2". */
bool thread_jumps(TacProgram& tac)
{
    std::map<std::string, std::string> forward;  // L1 -> L2
    for (std::size_t i = 0; i < tac.code.size(); ++i) {
        if (tac.code[i].op != TacOp::Label) {
            continue;
        }
        std::size_t j = i + 1;
        while (j < tac.code.size() && tac.code[j].op == TacOp::Label) {
            ++j;
        }
        if (j < tac.code.size() && tac.code[j].op == TacOp::Goto && tac.code[j].label != tac.code[i].label) {
            forward[tac.code[i].label] = tac.code[j].label;
        }
    }
    bool changed = false;
    for (TacInstr& instr : tac.code) {
        const auto target = forward.find(instr.label);
        if (is_jump(instr) && target != forward.end() && forward.count(target->second) == 0) {
            instr.label = target->second;
            changed = true;
        }
    }
    return changed;
}

bool remove_unused_labels(TacProgram& tac)
{
    std::set<std::string> targets;
    for (const TacInstr& instr : tac.code) {
        if (is_jump(instr)) {
            targets.insert(instr.label);
        }
    }
    bool changed = false;
    std::vector<bool> dead(tac.code.size(), false);
    for (std::size_t i = 0; i < tac.code.size(); ++i) {
        if (tac.code[i].op == TacOp::Label && targets.count(tac.code[i].label) == 0) {
            dead[i] = true;
            changed = true;
        }
    }
    remove_marked(tac, dead);
    return changed;
}

}  // namespace

bool citu_simplify_jumps(TacProgram& tac)
{
    bool changed = decide_constant_conditions(tac);
    changed |= remove_useless_code(tac);
    changed |= thread_jumps(tac);
    changed |= remove_unused_labels(tac);
    return changed;
}

bool citu_remove_dead_stores(TacProgram& tac)
{
    const std::vector<BasicBlock> blocks = citu_basic_blocks(tac);
    const std::vector<std::set<std::string>> live_out = citu_live_out(tac, blocks);
    std::vector<bool> dead(tac.code.size(), false);
    bool changed = false;
    for (std::size_t b = 0; b < blocks.size(); ++b) {
        std::set<std::string> live = live_out[b];
        for (std::size_t i = blocks[b].end; i-- > blocks[b].begin;) {  // Walk the block backwards.
            const TacInstr& instr = tac.code[i];
            if (writes_value(instr)) {
                if (live.count(instr.dest.name) == 0) {
                    dead[i] = true;
                    changed = true;
                    continue;
                }
                live.erase(instr.dest.name);
            }
            for (const Operand* operand : read_operands(instr)) {
                if (!is_constant(*operand)) {
                    live.insert(operand->name);
                }
            }
        }
    }
    remove_marked(tac, dead);
    return changed;
}
