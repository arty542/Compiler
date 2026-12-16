#include "optimizer/optimizer.h"

#include "optimizer/opt_global.h"
#include "optimizer/opt_local.h"

#include <vector>

namespace {

/* A pass returns true when it changed the program. */
using Pass = bool (*)(TacProgram&);

const std::vector<Pass>& passes()
{
    static const std::vector<Pass> list = {
        citu_propagate_constants,  // Optimizer 1
        citu_propagate_copies,
        citu_reuse_expressions,
        citu_remove_unused_temporaries,
        citu_simplify_jumps,  // Optimizer 2
        citu_remove_dead_stores,
    };
    return list;
}

/* Enough rounds for every program seen so far; it only stops endless
   back-and-forth between passes, which should never happen. */
constexpr int max_rounds = 50;

}  // namespace

void citu_optimize(TacProgram& tac)
{
    for (int round = 0; round < max_rounds; ++round) {
        bool changed = false;
        for (Pass pass : passes()) {
            changed |= pass(tac);
        }
        if (!changed) {
            return;
        }
    }
}
