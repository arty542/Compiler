#include "optimizer/tac_blocks.h"

#include "optimizer/opt_common.h"

#include <sstream>

namespace {

bool is_jump(const TacInstr& instr)
{
    return instr.op == TacOp::Goto || instr.op == TacOp::IfGoto;
}

/* The instruction indexes where a block starts: the first instruction,
   every label and every instruction right after a jump. */
std::vector<std::size_t> leaders(const TacProgram& tac)
{
    std::vector<std::size_t> starts;
    for (std::size_t i = 0; i < tac.code.size(); ++i) {
        const bool after_jump = i > 0 && is_jump(tac.code[i - 1]);
        if (i == 0 || tac.code[i].op == TacOp::Label || after_jump) {
            starts.push_back(i);
        }
    }
    return starts;
}

/* A block continues into the next block unless it ends with "goto"; it
   also goes to the target of its final goto or if-goto. */
void link_successors(const TacProgram& tac, std::vector<BasicBlock>& blocks)
{
    std::map<std::string, std::size_t> block_of_label;
    for (std::size_t b = 0; b < blocks.size(); ++b) {
        const TacInstr& first = tac.code[blocks[b].begin];
        if (first.op == TacOp::Label) {
            block_of_label[first.label] = b;
        }
    }
    for (std::size_t b = 0; b < blocks.size(); ++b) {
        const TacInstr& last = tac.code[blocks[b].end - 1];
        if (last.op != TacOp::Goto && b + 1 < blocks.size()) {
            blocks[b].successors.push_back(b + 1);
        }
        if (is_jump(last)) {
            blocks[b].successors.push_back(block_of_label.at(last.label));
        }
    }
}

}  // namespace

std::vector<BasicBlock> citu_basic_blocks(const TacProgram& tac)
{
    std::vector<BasicBlock> blocks;
    const std::vector<std::size_t> starts = leaders(tac);
    for (std::size_t i = 0; i < starts.size(); ++i) {
        const std::size_t end = i + 1 < starts.size() ? starts[i + 1] : tac.code.size();
        blocks.push_back({starts[i], end, {}});
    }
    link_successors(tac, blocks);
    return blocks;
}

namespace {

/* What a block reads before writing it (uses) and what it writes (defs). */
struct UseDef {
    std::set<std::string> uses;
    std::set<std::string> defs;
};

UseDef use_def(const TacProgram& tac, const BasicBlock& block)
{
    UseDef result;
    for (std::size_t i = block.begin; i < block.end; ++i) {
        for (const Operand* operand : read_operands(tac.code[i])) {
            if (!is_constant(*operand) && result.defs.count(operand->name) == 0) {
                result.uses.insert(operand->name);
            }
        }
        if (writes_value(tac.code[i])) {
            result.defs.insert(tac.code[i].dest.name);
        }
    }
    return result;
}

std::set<std::string> declared_variables(const TacProgram& tac)
{
    std::set<std::string> names;
    for (const TacInstr& instr : tac.code) {
        if (instr.op == TacOp::Declare) {
            names.insert(instr.dest.name);
        }
    }
    return names;
}

}  // namespace

/* live_in(b) = uses(b) + (live_out(b) - defs(b)), and live_out(b) is the
   union of live_in over b's successors. Repeated until nothing changes. */
std::vector<std::set<std::string>> citu_live_out(const TacProgram& tac, const std::vector<BasicBlock>& blocks)
{
    std::vector<UseDef> info;
    for (const BasicBlock& block : blocks) {
        info.push_back(use_def(tac, block));
    }
    const std::set<std::string> at_end = declared_variables(tac);
    std::vector<std::set<std::string>> live_in(blocks.size());
    std::vector<std::set<std::string>> live_out(blocks.size());
    for (bool changed = true; changed;) {
        changed = false;
        for (std::size_t b = blocks.size(); b-- > 0;) {
            std::set<std::string> out = blocks[b].successors.empty() ? at_end : std::set<std::string>{};
            for (std::size_t next : blocks[b].successors) {
                out.insert(live_in[next].begin(), live_in[next].end());
            }
            std::set<std::string> in = info[b].uses;
            for (const std::string& name : out) {
                if (info[b].defs.count(name) == 0) {
                    in.insert(name);
                }
            }
            changed |= in != live_in[b] || out != live_out[b];
            live_in[b] = std::move(in);
            live_out[b] = std::move(out);
        }
    }
    return live_out;
}

void citu_print_blocks(const TacProgram& tac, std::ostream& output)
{
    const std::vector<BasicBlock> blocks = citu_basic_blocks(tac);
    const std::vector<std::set<std::string>> live = citu_live_out(tac, blocks);
    for (std::size_t b = 0; b < blocks.size(); ++b) {
        output << "Block B" << b << " ->";
        if (blocks[b].successors.empty()) {
            output << " (end of program)";
        }
        for (std::size_t next : blocks[b].successors) {
            output << " B" << next;
        }
        output << "  (live at end:";
        for (const std::string& name : live[b]) {
            output << ' ' << name;
        }
        output << ")\n";
        TacProgram part;
        part.code.assign(tac.code.begin() + blocks[b].begin, tac.code.begin() + blocks[b].end);
        std::ostringstream text;
        citu_print_tac(part, text);
        std::istringstream lines(text.str());
        for (std::string line; std::getline(lines, line);) {
            output << "    " << line << '\n';
        }
    }
}
