#ifndef CITU_OPT_COMMON_H
#define CITU_OPT_COMMON_H

/* Small helpers shared by the optimizer passes. */

#include "codegen/tac.h"

#include <vector>

/* Copy, Convert and Add compute a value into dest. */
bool writes_value(const TacInstr& instr);

/* The operands an instruction reads (left and/or right), so a pass can
   inspect or replace them. */
std::vector<Operand*> read_operands(TacInstr& instr);
std::vector<const Operand*> read_operands(const TacInstr& instr);

bool is_constant(const Operand& operand);

/* left + right for two constants, with the machine's wraparound. */
Operand fold_add(const Operand& left, const Operand& right, Symbol type);

/* A constant widened to `type` (an integer may become a real). */
Operand fold_convert(const Operand& constant, Symbol type);

/* Whether "left relation right" holds for two constants. */
bool fold_compare(Relation relation, const Operand& left, const Operand& right);

/* Deletes the instructions whose `dead` entry is true. */
void remove_marked(TacProgram& tac, const std::vector<bool>& dead);

#endif
