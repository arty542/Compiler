#include "citu.h"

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

static void compute_sets(Grammar *grammar)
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

    grammar->follow[P] = terminal_bit(END);
    do {
        changed = false;
        for (int i = 1; i < RULES; ++i) {
            const Production *rule = &rules[i];
            for (int j = 0; j < rule->length; ++j) {
                const Symbol symbol = rule->rhs[j];
                if (symbol >= NONTERMINALS) {
                    continue;
                }
                const std::uint32_t suffix = sequence_first(
                    grammar, rule->rhs + j + 1, rule->length - j - 1);
                std::uint32_t added = suffix & ~epsilon;
                if (suffix & epsilon) {
                    added |= grammar->follow[rule->lhs];
                }
                changed |= (added & ~grammar->follow[symbol]) != 0;
                grammar->follow[symbol] |= added;
            }
        }
    } while (changed);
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

static bool parse(const Grammar *grammar, const Token *tokens, std::size_t count,
                  bool trace, std::vector<ParseNode>& tree)
{
    tree.clear();
    tree.push_back({P, 0, {}});
    std::vector<StackEntry> stack{{END, 0}, {P, 0}};
    std::size_t pos = 0;
    bool accepted = false;
    if (trace) {
        std::puts("\nStep | Stack (top first) | Remaining input | Action");
    }

    std::size_t step = 1;
    for (;; ++step) {
        const Token *lookahead = &tokens[pos];
        const Symbol symbol = stack.back().symbol;
        const std::size_t node = stack.back().node;
        if (trace) {
            print_step(step, stack, tokens, pos, count);
        }
        if (symbol == END && lookahead->kind == END) {
            if (trace) {
                std::puts("ACCEPT");
            }
            std::printf("Accepted in %zu steps.\n", step);
            accepted = true;
            break;
        }

        if (symbol >= NONTERMINALS && symbol == lookahead->kind) {
            tree[node].token_index = pos;
            if (trace) {
                std::printf("Match %s\n", citu_symbol_names[symbol]);
            }
            stack.pop_back();
            ++pos;
            continue;
        }

        const int choice = symbol < NONTERMINALS
            ? grammar->table[symbol][lookahead->kind - NONTERMINALS] : 0;
        if (!choice) {
            if (trace) {
                std::puts("ERROR");
            }
            std::fprintf(stderr, "Syntax error at %zu:%zu: found %s while expecting %s.\n",
                    lookahead->line, lookahead->column, citu_symbol_names[lookahead->kind], citu_symbol_names[symbol]);
            break;
        }

        if (trace) {
            print_rule(choice);
        }
        const Production *rule = &rules[choice];
        tree[node].token_index = pos;
        stack.pop_back();
        tree[node].children.reserve(rule->length);
        for (int i = 0; i < rule->length; ++i) {
            const std::size_t child = tree.size();
            tree.push_back({rule->rhs[i], pos, {}});
            tree[node].children.push_back(child);
        }
        for (int i = rule->length; i > 0; --i) {
            stack.push_back({rule->rhs[i - 1], tree[node].children[i - 1]});
        }
    }

    return accepted;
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
