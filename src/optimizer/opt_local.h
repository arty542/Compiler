#ifndef CITU_OPT_LOCAL_H
#define CITU_OPT_LOCAL_H

/*
 * Optimizer 1: improvements inside each basic block. Inside a block the
 * instructions always run in order, so a pass can simply walk them from
 * top to bottom and remember facts such as "x_1 holds 4" until x_1 is
 * written again. Each pass returns true if it changed the program.
 */

#include "codegen/tac.h"

/* Replaces variables that hold a known constant by that constant, and
   computes additions and conversions of constants. */
bool citu_propagate_constants(TacProgram& tac);

/* After "t = x", later reads of t in the same block read x directly, as long
   as neither t nor x has been written again. */
bool citu_propagate_copies(TacProgram& tac);

/* When a block computes the same addition or conversion twice and none of
   its operands changed in between, the second becomes a copy of the first
   result (common subexpression elimination). */
bool citu_reuse_expressions(TacProgram& tac);

/* Deletes instructions that compute a temporary nobody reads, and copies of
   a variable into itself ("x = x"). Temporaries only live inside one
   statement, so a temporary with no reads anywhere is never needed. */
bool citu_remove_unused_temporaries(TacProgram& tac);

#endif
