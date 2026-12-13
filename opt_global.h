#ifndef CITU_OPT_GLOBAL_H
#define CITU_OPT_GLOBAL_H

/*
 * Optimizer 2: improvements across basic blocks, which need to know how
 * control can flow from one block to another. Each pass returns true if
 * it changed the program.
 */

#include "tac.h"

/* Decides conditions on two constants, removes jumps to the next line,
   code that can never run, jumps to jumps and labels nothing jumps to. */
bool citu_simplify_jumps(TacProgram& tac);

#endif
