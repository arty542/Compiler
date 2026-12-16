#include "common/citu.h"

#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

/* Remembers how far the lexer has read and the line and column of that point. */
struct Scanner {
    std::string_view source;
    std::size_t pos = 0;
    std::size_t line = 1;
    std::size_t column = 1;

    bool at_end() const
    {
        return pos >= source.size();
    }

    /* Returns the character `ahead` places after the current one, or '\0' past the end. */
    char peek(std::size_t ahead = 0) const
    {
        return pos + ahead < source.size() ? source[pos + ahead] : '\0';
    }
};

bool digit(char ch)
{
    return ch >= '0' && ch <= '9';
}

bool identifier_start(char ch)
{
    return ch == '_' || (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
}

bool identifier_continue(char ch)
{
    return identifier_start(ch) || digit(ch);
}

Symbol word_kind(std::string_view word)
{
    for (int kind = INT16; kind <= KHATAM; ++kind) {
        if (word == citu_symbol_names[kind]) {
            return static_cast<Symbol>(kind);
        }
    }
    return ID;
}

Symbol punctuation_kind(char ch)
{
    switch (ch) {
        case '(': return LP;
        case ')': return RP;
        case '[': return LB;
        case ']': return RB;
        case '<': return LT;
        case '=': return EQ;
        case '+': return PLUS;
        case ';': return SEMI;
        default: return SYMBOLS;
    }
}

/* Skips one line ending ("\n", "\r" or "\r\n"). Returns false if there is none. */
bool skip_newline(Scanner& scanner)
{
    const char ch = scanner.peek();
    if (ch != '\r' && ch != '\n') {
        return false;
    }
    ++scanner.pos;
    if (ch == '\r' && scanner.peek() == '\n') {
        ++scanner.pos;
    }
    ++scanner.line;
    scanner.column = 1;
    return true;
}

/* Skips one space-like character. Returns false if there is none. */
bool skip_space(Scanner& scanner)
{
    const char ch = scanner.peek();
    if (ch != ' ' && ch != '\t' && ch != '\f' && ch != '\v') {
        return false;
    }
    ++scanner.pos;
    ++scanner.column;
    return true;
}

/* Reads an identifier or keyword, such as "medalo" or "total". */
Symbol read_word(Scanner& scanner)
{
    const std::size_t start = scanner.pos;
    while (identifier_continue(scanner.peek())) {
        ++scanner.pos;
    }
    return word_kind(scanner.source.substr(start, scanner.pos - start));
}

/* Reads a whole number such as "42" or a decimal number such as "2.5". */
Symbol read_number(Scanner& scanner)
{
    while (digit(scanner.peek())) {
        ++scanner.pos;
    }
    if (scanner.peek() == '.' && digit(scanner.peek(1))) {
        scanner.pos += 2;
        while (digit(scanner.peek())) {
            ++scanner.pos;
        }
    }
    return NUM;
}

/* Reads one token and adds it to `tokens`. Returns false for an unknown character. */
bool read_token(Scanner& scanner, std::vector<Token>& tokens)
{
    const std::size_t start = scanner.pos;
    const char ch = scanner.peek();
    Symbol kind;
    if (identifier_start(ch)) {
        kind = read_word(scanner);
    } else if (digit(ch)) {
        kind = read_number(scanner);
    } else {
        kind = punctuation_kind(ch);
        if (kind == SYMBOLS) {
            std::cerr << "Lexical error at " << scanner.line << ':' << scanner.column
                      << ": unexpected byte "
                      << static_cast<unsigned>(static_cast<unsigned char>(ch)) << ".\n";
            return false;
        }
        ++scanner.pos;
    }

    const std::size_t length = scanner.pos - start;
    tokens.push_back({kind, scanner.line, scanner.column,
                      std::string(scanner.source.substr(start, length))});
    scanner.column += length;
    return true;
}

}  // namespace

bool citu_lex(std::string_view source, std::vector<Token>& tokens)
{
    Scanner scanner;
    scanner.source = source;
    while (!scanner.at_end()) {
        if (skip_newline(scanner) || skip_space(scanner)) {
            continue;
        }
        if (!read_token(scanner, tokens)) {
            return false;
        }
    }
    tokens.push_back({END, scanner.line, scanner.column, "$"});
    return true;
}
