#ifndef CITU_OPT_LOCAL_H
#define CITU_OPT_LOCAL_H

/*
 * Optimizer 1: improvements inside each basic block. Inside a block the
 * instructions always run in order, so a pass can simply walk them from
 * top to bottom and remember facts such as "x_1 holds 4" until x_1 is
 * written again. Each pass returns true if it changed the program.
 */

#include "tac.h"

/* Replaces variables that hold a known constant by that constant, and
   computes additions and conversions of constants. */
bool citu_propagate_constants(TacProgram& tac);

#endif
