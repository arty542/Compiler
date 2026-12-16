#include "common/citu.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

enum { TERMINALS = SYMBOLS - NONTERMINALS };
static_assert(TERMINALS < 32, "The FIRST set needs one bit for epsilon.");

const char *const citu_symbol_names[SYMBOLS] = {
    "P", "L", "S", "T", "O", "C", "R", "E", "Q", "F", "V", "J",
    "int16", "int32", "uint16", "uint32", "real", "char",
    "main", "jabtak", "agar", "magar", "nikal", "medalo", "shro", "khatam",
    "id", "num", "(", ")", "[", "]", "<", "=", "+", ";", "$"
};

struct Production {
    Symbol lhs;
    int length;
    Symbol rhs[8];
};

static const Production rules[] = {
    {P, 0, {}}, /* Table entry 0 means no production. */
    {P, 6, {MAIN, LP, RP, SHRO, L, KHATAM}},
    {L, 2, {S, L}},
    {L, 0, {}},
    {S, 3, {T, ID, SEMI}},
    {S, 7, {JABTAK, LP, C, RP, SHRO, L, KHATAM}},
    {S, 8, {AGAR, LP, C, RP, SHRO, L, O, KHATAM}},
    {S, 2, {NIKAL, SEMI}},
    {S, 4, {V, MEDALO, E, SEMI}},
    {O, 2, {MAGAR, L}},
    {O, 0, {}},
    {T, 1, {INT16}},
    {T, 1, {INT32}},
    {T, 1, {UINT16}},
    {T, 1, {UINT32}},
    {T, 1, {REAL}},
    {T, 1, {CHAR}},
    {C, 3, {E, R, E}},
    {R, 1, {LT}},
    {R, 1, {EQ}},
    {E, 2, {F, Q}},
    {Q, 3, {PLUS, F, Q}},
    {Q, 0, {}},
    {F, 1, {V}},
    {F, 1, {NUM}},
    {F, 3, {LP, E, RP}},
    {V, 2, {ID, J}},
    {J, 3, {LB, E, RB}},
    {J, 0, {}}
};

enum { RULES = sizeof rules / sizeof rules[0] };
static constexpr std::uint32_t epsilon = std::uint32_t{1} << 31;

struct Grammar {
    std::uint32_t first[SYMBOLS];
    std::uint32_t follow[NONTERMINALS];
    int table[NONTERMINALS][TERMINALS];
};

static std::uint32_t terminal_bit(int symbol)
{
    return std::uint32_t{1} << (symbol - NONTERMINALS);
}

static std::uint32_t sequence_first(const Grammar *grammar, const Symbol *rhs, int length)
{
    std::uint32_t result = 0;
    for (int i = 0; i < length; ++i) {
        const std::uint32_t first = grammar->first[rhs[i]];
        result |= first & ~epsilon;
        if (!(first & epsilon)) {
            return result;
        }
    }
    return result | epsilon;
}

/* FIRST(X) is the set of terminals that can begin something X produces. */
static void compute_first(Grammar *grammar)
{
    for (int symbol = NONTERMINALS; symbol < SYMBOLS; ++symbol) {
        grammar->first[symbol] = terminal_bit(symbol);
    }

    bool changed;
    do {
        changed = false;
        for (int i = 1; i < RULES; ++i) {
            const Production *rule = &rules[i];
            const std::uint32_t added = sequence_first(grammar, rule->rhs, rule->length);
            changed |= (added & ~grammar->first[rule->lhs]) != 0;
            grammar->first[rule->lhs] |= added;
        }
    } while (changed);
}

/* Adds to FOLLOW sets what can come after the nonterminal at rhs[j]. */
static bool add_follow(Grammar *grammar, const Production *rule, int j)
{
    const Symbol symbol = rule->rhs[j];
    const std::uint32_t suffix = sequence_first(grammar, rule->rhs + j + 1, rule->length - j - 1);
    std::uint32_t added = suffix & ~epsilon;
    if (suffix & epsilon) {
        added |= grammar->follow[rule->lhs];
    }
    const bool changed = (added & ~grammar->follow[symbol]) != 0;
    grammar->follow[symbol] |= added;
    return changed;
}

/* FOLLOW(X) is the set of terminals that can appear right after X. */
static void compute_follow(Grammar *grammar)
{
    grammar->follow[P] = terminal_bit(END);
    bool changed;
    do {
        changed = false;
        for (int i = 1; i < RULES; ++i) {
            for (int j = 0; j < rules[i].length; ++j) {
                if (rules[i].rhs[j] < NONTERMINALS) {
                    changed |= add_follow(grammar, &rules[i], j);
                }
            }
        }
    } while (changed);
}

static void compute_sets(Grammar *grammar)
{
    compute_first(grammar);
    compute_follow(grammar);
}

static bool build_table(Grammar *grammar)
{
    compute_sets(grammar);
    for (int i = 1; i < RULES; ++i) {
        const Production *rule = &rules[i];
        std::uint32_t select = sequence_first(grammar, rule->rhs, rule->length);
        if (select & epsilon) {
            select |= grammar->follow[rule->lhs];
        }
        for (int symbol = NONTERMINALS; symbol < SYMBOLS; ++symbol) {
            if (!(select & terminal_bit(symbol))) {
                continue;
            }
            int *const cell = &grammar->table[rule->lhs][symbol - NONTERMINALS];
            if (*cell) {
                std::fprintf(stderr, "LL(1) conflict at [%s, %s]: rules %d and %d.\n",
                        citu_symbol_names[rule->lhs], citu_symbol_names[symbol], *cell, i);
                return false;
            }
            *cell = i;
        }
    }
    return true;
}

static void print_rule(int i)
{
    const Production *rule = &rules[i];
    std::printf("%d: %s ->", i, citu_symbol_names[rule->lhs]);
    if (!rule->length) {
        std::printf(" epsilon");
    }
    for (int j = 0; j < rule->length; ++j) {
        std::printf(" %s", citu_symbol_names[rule->rhs[j]]);
    }
    std::putchar('\n');
}

static void print_set(std::uint32_t set)
{
    std::printf("{");
    for (int symbol = NONTERMINALS; symbol < SYMBOLS; ++symbol) {
        if (set & terminal_bit(symbol)) {
            std::printf(" %s", citu_symbol_names[symbol]);
        }
    }
    if (set & epsilon) {
        std::printf(" epsilon");
    }
    std::puts(" }");
}

static void print_grammar(const Grammar *grammar)
{
    std::puts("Productions");
    for (int i = 1; i < RULES; ++i) {
        print_rule(i);
    }
    std::puts("\nFIRST and FOLLOW sets");
    for (int row = 0; row < NONTERMINALS; ++row) {
        std::printf("FIRST(%s) = ", citu_symbol_names[row]);
        print_set(grammar->first[row]);
        std::printf("FOLLOW(%s) = ", citu_symbol_names[row]);
        print_set(grammar->follow[row]);
    }
    std::puts("\nLL(1) lookup table (0 = error)");
    std::printf("%-8s", "Symbol");
    for (int i = NONTERMINALS; i < SYMBOLS; ++i) {
        std::printf("%8s", citu_symbol_names[i]);
    }
    std::putchar('\n');
    for (int row = 0; row < NONTERMINALS; ++row) {
        std::printf("%-8s", citu_symbol_names[row]);
        for (int col = 0; col < TERMINALS; ++col) {
            std::printf("%8d", grammar->table[row][col]);
        }
        std::putchar('\n');
    }
    std::puts("No conflicts.");
}

struct StackEntry {
    Symbol symbol;
    std::size_t node;
};

static void print_step(std::size_t step, const std::vector<StackEntry>& stack,
                       const Token *tokens, std::size_t pos, std::size_t count)
{
    std::printf("%zu |", step);
    for (std::size_t i = stack.size(); i > 0; --i) {
        std::printf(" %s", citu_symbol_names[stack[i - 1].symbol]);
    }
    std::printf(" |");
    for (std::size_t i = pos; i < count; ++i) {
        std::printf(" %s", citu_symbol_names[tokens[i].kind]);
    }
    std::printf(" | ");
}

/* Everything the parser needs while it works through the tokens. */
struct ParserState {
    const Grammar *grammar;
    const Token *tokens;
    bool trace;
    std::vector<ParseNode>& tree;
    std::vector<StackEntry> stack;
    std::size_t pos;
};

enum class StepResult { Continue, Accepted, Failed };

/* The terminal on top of the stack equals the next token: consume both. */
static void match_terminal(ParserState& state, Symbol symbol, std::size_t node)
{
    state.tree[node].token_index = state.pos;
    if (state.trace) {
        std::printf("Match %s\n", citu_symbol_names[symbol]);
    }
    state.stack.pop_back();
    ++state.pos;
}

/* Replaces the nonterminal on top of the stack with the right-hand side of
   rule `choice`, and adds one parse-tree child per right-hand symbol. */
static void expand_rule(ParserState& state, int choice, std::size_t node)
{
    if (state.trace) {
        print_rule(choice);
    }
    const Production *rule = &rules[choice];
    std::vector<ParseNode>& tree = state.tree;
    tree[node].token_index = state.pos;
    state.stack.pop_back();
    tree[node].children.reserve(rule->length);
    for (int i = 0; i < rule->length; ++i) {
        const std::size_t child = tree.size();
        tree.push_back({rule->rhs[i], state.pos, {}});
        tree[node].children.push_back(child);
    }
    for (int i = rule->length; i > 0; --i) {
        state.stack.push_back({rule->rhs[i - 1], tree[node].children[i - 1]});
    }
}

static void report_syntax_error(const Token *lookahead, Symbol expected, bool trace)
{
    if (trace) {
        std::puts("ERROR");
    }
    std::fprintf(stderr, "Syntax error at %zu:%zu: found %s while expecting %s.\n",
                 lookahead->line, lookahead->column, citu_symbol_names[lookahead->kind],
                 citu_symbol_names[expected]);
}

/* Performs one parser step: accept, match a terminal, expand a rule, or fail. */
static StepResult parse_step(ParserState& state, std::size_t step, std::size_t count)
{
    const Token *lookahead = &state.tokens[state.pos];
    const Symbol symbol = state.stack.back().symbol;
    const std::size_t node = state.stack.back().node;
    if (state.trace) {
        print_step(step, state.stack, state.tokens, state.pos, count);
    }
    if (symbol == END && lookahead->kind == END) {
        if (state.trace) {
            std::puts("ACCEPT");
        }
        std::printf("Accepted in %zu steps.\n", step);
        return StepResult::Accepted;
    }
    if (symbol >= NONTERMINALS && symbol == lookahead->kind) {
        match_terminal(state, symbol, node);
        return StepResult::Continue;
    }

    const int choice = symbol < NONTERMINALS
        ? state.grammar->table[symbol][lookahead->kind - NONTERMINALS] : 0;
    if (!choice) {
        report_syntax_error(lookahead, symbol, state.trace);
        return StepResult::Failed;
    }
    expand_rule(state, choice, node);
    return StepResult::Continue;
}

static bool parse(const Grammar *grammar, const Token *tokens, std::size_t count,
                  bool trace, std::vector<ParseNode>& tree)
{
    tree.clear();
    tree.push_back({P, 0, {}});
    ParserState state{grammar, tokens, trace, tree, {{END, 0}, {P, 0}}, 0};
    if (trace) {
        std::puts("\nStep | Stack (top first) | Remaining input | Action");
    }

    for (std::size_t step = 1;; ++step) {
        const StepResult result = parse_step(state, step, count);
        if (result != StepResult::Continue) {
            return result == StepResult::Accepted;
        }
    }
}

int citu_parse(const Token *tokens, std::size_t count, bool trace,
               std::vector<ParseNode>* tree)
{
    Grammar grammar{};
    if (!build_table(&grammar)) {
        return EXIT_FAILURE;
    }
    if (trace) {
        print_grammar(&grammar);
    }

    std::vector<ParseNode> local_tree;
    const bool accepted = parse(&grammar, tokens, count, trace,
                                tree ? *tree : local_tree);
    if (std::fflush(stdout) == EOF || std::ferror(stdout)) {
        std::fputs("Cannot write parser output.\n", stderr);
        return EXIT_FAILURE;
    }
    return accepted ? EXIT_SUCCESS : EXIT_FAILURE;
}
