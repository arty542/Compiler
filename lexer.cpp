#include "citu.h"

#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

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

bool tokenize(std::string_view source, std::vector<Token>& tokens)
{
    std::size_t pos = 0;
    std::size_t line = 1;
    std::size_t column = 1;

    while (pos < source.size()) {
        const char ch = source[pos];
        if (ch == '\r' || ch == '\n') {
            ++pos;
            if (ch == '\r' && pos < source.size() && source[pos] == '\n') {
                ++pos;
            }
            ++line;
            column = 1;
            continue;
        }
        if (ch == ' ' || ch == '\t' || ch == '\f' || ch == '\v') {
            ++pos;
            ++column;
            continue;
        }

        const std::size_t start = pos++;
        Symbol kind;
        if (identifier_start(ch)) {
            while (pos < source.size() && identifier_continue(source[pos])) {
                ++pos;
            }
            kind = word_kind(source.substr(start, pos - start));
        } else if (digit(ch)) {
            while (pos < source.size() && digit(source[pos])) {
                ++pos;
            }
            if (pos + 1 < source.size() && source[pos] == '.' && digit(source[pos + 1])) {
                pos += 2;
                while (pos < source.size() && digit(source[pos])) {
                    ++pos;
                }
            }
            kind = NUM;
        } else {
            kind = punctuation_kind(ch);
            if (kind == SYMBOLS) {
                std::cerr << "Lexical error at " << line << ':' << column
                          << ": unexpected byte " << static_cast<unsigned>(
                                 static_cast<unsigned char>(ch)) << ".\n";
                return false;
            }
        }

        tokens.push_back({kind, line, column, std::string(source.substr(start, pos - start))});
        column += pos - start;
    }

    tokens.push_back({END, line, column, "$"});
    return true;
}

bool lex_file(const char* path, std::vector<Token>& tokens)
{
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        std::cerr << "Cannot open " << path << ".\n";
        return false;
    }

    std::string source;
    char chunk[8192];
    while (input.read(chunk, sizeof chunk) || input.gcount() != 0) {
        source.append(chunk, static_cast<std::size_t>(input.gcount()));
    }
    if (!input.eof() || input.bad()) {
        std::cerr << "Cannot read " << path << ".\n";
        return false;
    }
    return tokenize(source, tokens);
}

}  // namespace

int main(int argc, char** argv)
{
    const std::string_view mode = argc == 3 ? argv[2] : "";
    if (argc < 2 || argc > 3 || (argc == 3 && mode != "--check" && mode != "--codegen")) {
        std::cerr << "Usage: citu <source.citu> [--check|--codegen]\n";
        return 1;
    }

    std::vector<Token> tokens;
    if (!lex_file(argv[1], tokens)) {
        return 1;
    }
    const bool trace = argc == 2;
    std::vector<ParseNode> tree;
    if (citu_parse(tokens.data(), tokens.size(), trace, &tree) != 0) {
        return 1;
    }
    if (citu_analyze(tokens.data(), tree, trace) != 0) {
        return 1;
    }
    if (mode == "--codegen") {
        return citu_generate(tokens.data(), tree, argv[1]);
    }
    return 0;
}
