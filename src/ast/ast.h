#ifndef CITU_AST_H
#define CITU_AST_H

/*
 * The abstract syntax tree (AST) keeps only what a Citu program means.
 * Keywords, punctuation, empty grammar rules and the L and Q chains of the
 * parse tree are gone: statement lists are real lists and every addition is
 * one Add node. Later stages read this tree instead of the parse tree.
 */

#include "common/citu.h"

#include <cstddef>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

/* Marks a variable use or declaration that is not linked to a symbol table entry. */
constexpr std::size_t no_declaration = static_cast<std::size_t>(-1);

struct SourcePos {
    std::size_t line = 0;
    std::size_t column = 0;
};

enum class ExprKind { Number, Var, Add };

struct Expr {
    ExprKind kind = ExprKind::Number;
    SourcePos pos;        // Number and Var: the token. Add: the '+' sign.
    SourcePos start;      // The first token of this expression in the source.
    std::string text;     // Number: its spelling. Var: the variable name.
    std::unique_ptr<Expr> left;   // Add: the left operand.
    std::unique_ptr<Expr> right;  // Add: the right operand.
    std::unique_ptr<Expr> index;  // Var: the expression inside [ ], if any.

    // Filled in by the semantic analyzer:
    std::size_t declaration = no_declaration;  // Var: the symbol table entry it refers to.
    Symbol type = SYMBOLS;                     // The expression's type; SYMBOLS if invalid.
};

enum class CompareOp { Less, Equal };

struct Condition {
    CompareOp op = CompareOp::Less;
    SourcePos pos;        // The '<' or '=' sign.
    std::unique_ptr<Expr> left;
    std::unique_ptr<Expr> right;
};

enum class StmtKind { Declare, Assign, If, While, Break };

struct Stmt {
    StmtKind kind = StmtKind::Break;
    SourcePos pos;        // Declare: the name. Assign: the target. Others: the keyword.
    SourcePos start;      // The first token of the statement.

    Symbol type = SYMBOLS;            // Declare: the declared type, such as INT16.
    std::string name;                 // Declare: the declared name.
    std::size_t declaration = no_declaration;  // Declare: its symbol table entry (semantic).

    std::unique_ptr<Expr> target;     // Assign: the variable that receives the value.
    std::unique_ptr<Expr> value;      // Assign: the expression after medalo.

    Condition condition;              // If and While.
    std::vector<Stmt> body;           // If: the agar branch. While: the loop body.
    bool has_else = false;            // If: whether a magar branch exists.
    std::vector<Stmt> else_body;      // If: the magar branch.
};

struct Program {
    std::vector<Stmt> body;
};

/* Builds the AST from a successfully parsed program. Returns false after
   reporting an error, for example when nesting is unreasonably deep. */
bool citu_build_ast(const Token *tokens, const std::vector<ParseNode>& tree, Program& program);

/* Prints the AST as an indented outline, one statement per line. */
void citu_print_ast(const Program& program, std::ostream& output);

#endif
