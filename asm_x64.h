#ifndef CITU_ASM_X64_H
#define CITU_ASM_X64_H

#include "tac.h"

#include <ostream>

/* Writes x86-64 assembly (GNU assembler, Intel syntax) for a TAC program. */
void citu_write_assembly(const TacProgram& tac, std::ostream& output);

#endif
