#ifndef CITU_TAC_RUN_H
#define CITU_TAC_RUN_H

#include "codegen/tac.h"

#include <ostream>

/* Runs a TAC program inside the compiler and prints the final value of every
   declared variable, one per line, such as "x_1 : int16 = 5". Variables start
   at zero. Returns 0 on success, or 1 if the program does not finish in time. */
int citu_run_tac(const TacProgram& tac, std::ostream& output);

#endif
