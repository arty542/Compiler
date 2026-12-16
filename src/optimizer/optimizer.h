#ifndef CITU_OPTIMIZER_H
#define CITU_OPTIMIZER_H

/*
 * The optimizer (-O2) rewrites a TAC program into a shorter one that leaves
 * every declared variable with the same final value.
 *   Optimizer 1 works inside each basic block (opt_local.cpp).
 *   Optimizer 2 works across blocks, using the control flow graph
 *   (opt_global.cpp).
 */

#include "codegen/tac.h"

/* Runs all passes again and again until none of them changes anything. */
void citu_optimize(TacProgram& tac);

#endif
