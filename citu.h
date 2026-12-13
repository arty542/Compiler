#ifndef CITU_H
#define CITU_H

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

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
    std::string text;
};

struct ParseNode {
    Symbol symbol;
    std::size_t token_index;
    std::vector<std::size_t> children;
};

extern const char *const citu_symbol_names[SYMBOLS];

/* Splits source text into tokens. The sequence ends with an END token. */
bool citu_lex(std::string_view source, std::vector<Token>& tokens);

/* The lexer supplies a sequence of terminal tokens ending with END. */
int citu_parse(const Token *tokens, std::size_t count, bool trace,
               std::vector<ParseNode>* tree = nullptr);

int citu_analyze(const Token *tokens, const std::vector<ParseNode>& tree, bool trace);

int citu_generate(const Token *tokens, const std::vector<ParseNode>& tree,
                  const std::string& source_path);

#endif
