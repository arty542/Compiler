#include "tac_blocks.h"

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

void citu_print_blocks(const TacProgram& tac, std::ostream& output)
{
    const std::vector<BasicBlock> blocks = citu_basic_blocks(tac);
    for (std::size_t b = 0; b < blocks.size(); ++b) {
        output << "Block B" << b << " ->";
        if (blocks[b].successors.empty()) {
            output << " (end of program)";
        }
        for (std::size_t next : blocks[b].successors) {
            output << " B" << next;
        }
        output << '\n';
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
