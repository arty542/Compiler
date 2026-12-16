#ifndef CITU_TAC_BLOCKS_H
#define CITU_TAC_BLOCKS_H

/*
 * Basic blocks and the control flow graph (CFG) of a TAC program.
 *
 * A basic block is a run of TAC instructions that always executes from top
 * to bottom: only its first instruction can be jumped to, and only its last
 * one can jump away. A new block starts at every label and after every
 * jump. The CFG links each block to the blocks that can run right after it.
 */

#include "codegen/tac.h"

#include <cstddef>
#include <map>
#include <set>
#include <ostream>
#include <string>
#include <vector>

struct BasicBlock {
    std::size_t begin = 0;                // Index of the first instruction.
    std::size_t end = 0;                  // One past the last instruction.
    std::vector<std::size_t> successors;  // Blocks that can run next.
};

/* Splits the program into basic blocks, in program order, and fills in
   each block's successors. */
std::vector<BasicBlock> citu_basic_blocks(const TacProgram& tac);

/* Liveness: for each block, the variables and temporaries whose current
   value may still be read after the block ends. Every declared variable is
   live at the end of the program, because its final value is the result. */
std::vector<std::set<std::string>> citu_live_out(const TacProgram& tac, const std::vector<BasicBlock>& blocks);

/* Prints each block with its instructions, successors and live variables,
   for --blocks. */
void citu_print_blocks(const TacProgram& tac, std::ostream& output);

#endif
