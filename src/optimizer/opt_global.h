#ifndef CITU_OPT_GLOBAL_H
#define CITU_OPT_GLOBAL_H

/*
 * Optimizer 2: improvements across basic blocks, which need to know how
 * control can flow from one block to another. Each pass returns true if
 * it changed the program.
 */

#include "codegen/tac.h"

/* Decides conditions on two constants, removes jumps to the next line,
   code that can never run, jumps to jumps and labels nothing jumps to. */
bool citu_simplify_jumps(TacProgram& tac);

/* Deletes copies, additions and conversions whose result is not live: no
   later instruction can read it before it is written again, and it is not
   a declared variable's final value. */
bool citu_remove_dead_stores(TacProgram& tac);

#endif
