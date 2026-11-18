#ifndef CITU_H
#define CITU_H

#include <cstddef>

enum Symbol {
    P, L, S, T, O, C, R, E, Q, F, V, J, NONTERMINALS,
    INT16 = NONTERMINALS, INT32, UINT16, UINT32, REAL, CHAR,
    MAIN, JABTAK, AGAR, MAGAR, NIKAL, MEDALO, SHRO, KHATAM, ID, NUM,
    LP, RP, LB, RB, LT, EQ, PLUS, SEMI, END, SYMBOLS
};

struct Token {
    Symbol kind;
    std::size_t line;
    std::size_t column;
};

extern const char *const citu_symbol_names[SYMBOLS];

/* The lexer supplies a sequence of terminal tokens ending with END. */
int citu_parse(const Token *tokens, std::size_t count, bool trace);

#endif
