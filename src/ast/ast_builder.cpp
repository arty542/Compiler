#include "ast/ast.h"

#include <algorithm>
#include <iostream>
#include <string>
#include <utility>

/*
 * Turns the parse tree into an AST. This file and parser.cpp are the only
 * places that know the order of children in each grammar rule, for example
 * that rule 8 (S -> V medalo E ;) keeps the target in children[0] and the
 * expression in children[2].
 */

namespace {

/* Expressions and blocks nested deeper than this are refused, so that the
   recursive functions in later stages can never run out of stack space. */
constexpr int max_nesting = 1000;

/* An expression together with the height of its tree. */
struct BuiltExpr {
    std::unique_ptr<Expr> expr;
    int height = 0;
};

class Builder {
public:
    Builder(const Token* tokens, const std::vector<ParseNode>& tree)
        : tokens_(tokens), tree_(tree)
    {
    }

    bool build(Program& program)
    {
        const std::size_t root = 0;  // P -> main ( ) shro L khatam
        program.body = build_block(child(root, 4));
        return ok_;
    }

private:
    const Token* tokens_;
    const std::vector<ParseNode>& tree_;
    bool ok_ = true;
    int block_depth_ = 0;

    std::size_t child(std::size_t node, std::size_t n) const
    {
        return tree_[node].children[n];
    }

    Symbol symbol_of(std::size_t node) const
    {
        return tree_[node].symbol;
    }

    bool is_empty(std::size_t node) const
    {
        return tree_[node].children.empty();
    }

    const Token& token_of(std::size_t node) const
    {
        return tokens_[tree_[node].token_index];
    }

    SourcePos pos_of(std::size_t node) const
    {
        return {token_of(node).line, token_of(node).column};
    }

    void fail(const SourcePos& pos, const std::string& message)
    {
        if (ok_) {
            std::cerr << "Syntax error at " << pos.line << ':' << pos.column << ": " << message << '\n';
        }
        ok_ = false;
    }

    void check_nesting(int depth, const SourcePos& pos)
    {
        if (depth > max_nesting) {
            fail(pos, "nesting is deeper than " + std::to_string(max_nesting) + " levels.");
        }
    }

    /* L -> S L | epsilon. Walks the chain and collects the statements. */
    std::vector<Stmt> build_block(std::size_t list)
    {
        std::vector<Stmt> body;
        ++block_depth_;
        check_nesting(block_depth_, pos_of(list));
        while (ok_ && !is_empty(list)) {
            body.push_back(build_statement(child(list, 0)));
            list = child(list, 1);
        }
        --block_depth_;
        return body;
    }

    /* S has one rule per statement kind; its first child tells them apart. */
    Stmt build_statement(std::size_t statement)
    {
        Stmt stmt = build_statement_kind(statement);
        stmt.start = pos_of(statement);
        return stmt;
    }

    Stmt build_statement_kind(std::size_t statement)
    {
        switch (symbol_of(child(statement, 0))) {
            case T: return build_declare(statement);
            case V: return build_assign(statement);
            case AGAR: return build_if(statement);
            case JABTAK: return build_while(statement);
            case NIKAL: return build_break(statement);
            default: break;
        }
        fail(pos_of(statement), "unexpected statement in the parse tree.");
        return {};
    }

    /* S -> T id ;   and   T -> int16 | int32 | uint16 | uint32 | real | char */
    Stmt build_declare(std::size_t statement)
    {
        Stmt stmt;
        stmt.kind = StmtKind::Declare;
        stmt.type = symbol_of(child(child(statement, 0), 0));
        stmt.name = token_of(child(statement, 1)).text;
        stmt.pos = pos_of(child(statement, 1));
        return stmt;
    }

    /* S -> V medalo E ; */
    Stmt build_assign(std::size_t statement)
    {
        Stmt stmt;
        stmt.kind = StmtKind::Assign;
        stmt.target = build_variable(child(statement, 0)).expr;
        stmt.value = build_expression(child(statement, 2)).expr;
        stmt.pos = stmt.target->pos;
        return stmt;
    }

    /* S -> agar ( C ) shro L O khatam   and   O -> magar L | epsilon */
    Stmt build_if(std::size_t statement)
    {
        Stmt stmt;
        stmt.kind = StmtKind::If;
        stmt.pos = pos_of(child(statement, 0));
        stmt.condition = build_condition(child(statement, 2));
        stmt.body = build_block(child(statement, 5));
        const std::size_t otherwise = child(statement, 6);
        if (!is_empty(otherwise)) {
            stmt.has_else = true;
            stmt.else_body = build_block(child(otherwise, 1));
        }
        return stmt;
    }

    /* S -> jabtak ( C ) shro L khatam */
    Stmt build_while(std::size_t statement)
    {
        Stmt stmt;
        stmt.kind = StmtKind::While;
        stmt.pos = pos_of(child(statement, 0));
        stmt.condition = build_condition(child(statement, 2));
        stmt.body = build_block(child(statement, 5));
        return stmt;
    }

    /* S -> nikal ; */
    Stmt build_break(std::size_t statement)
    {
        Stmt stmt;
        stmt.kind = StmtKind::Break;
        stmt.pos = pos_of(statement);
        return stmt;
    }

    /* C -> E R E   and   R -> < | = */
    Condition build_condition(std::size_t condition)
    {
        const std::size_t relation = child(condition, 1);
        Condition result;
        result.op = symbol_of(child(relation, 0)) == LT ? CompareOp::Less : CompareOp::Equal;
        result.pos = pos_of(relation);
        result.left = build_expression(child(condition, 0)).expr;
        result.right = build_expression(child(condition, 2)).expr;
        return result;
    }

    /* E -> F Q   and   Q -> + F Q | epsilon. Each '+' becomes an Add node whose
       left side is everything before it, so additions group from the left. */
    BuiltExpr build_expression(std::size_t expression)
    {
        BuiltExpr result = build_factor(child(expression, 0));
        for (std::size_t tail = child(expression, 1); ok_ && !is_empty(tail); tail = child(tail, 2)) {
            BuiltExpr right = build_factor(child(tail, 1));
            auto add = std::make_unique<Expr>();
            add->kind = ExprKind::Add;
            add->pos = pos_of(tail);
            add->left = std::move(result.expr);
            add->right = std::move(right.expr);
            result.height = std::max(result.height, right.height) + 1;
            result.expr = std::move(add);
            check_nesting(result.height, pos_of(tail));
        }
        if (result.expr) {
            result.expr->start = pos_of(expression);
        }
        return result;
    }

    /* F -> V | num | ( E ) */
    BuiltExpr build_factor(std::size_t factor)
    {
        const std::size_t first = child(factor, 0);
        if (symbol_of(first) == V) {
            return build_variable(first);
        }
        if (symbol_of(first) == NUM) {
            return {leaf(ExprKind::Number, first), 1};
        }
        BuiltExpr inner = build_expression(child(factor, 1));
        ++inner.height;  // Count the parentheses as a level of nesting.
        check_nesting(inner.height, pos_of(factor));
        return inner;
    }

    /* V -> id J   and   J -> [ E ] | epsilon */
    BuiltExpr build_variable(std::size_t variable)
    {
        BuiltExpr result{leaf(ExprKind::Var, variable), 1};
        const std::size_t suffix = child(variable, 1);
        if (!is_empty(suffix)) {
            BuiltExpr index = build_expression(child(suffix, 1));
            result.expr->index = std::move(index.expr);
            result.height = index.height + 1;
            check_nesting(result.height, pos_of(suffix));
        }
        return result;
    }

    /* A number or variable name, taken from the token at `node`. */
    std::unique_ptr<Expr> leaf(ExprKind kind, std::size_t node) const
    {
        auto expr = std::make_unique<Expr>();
        expr->kind = kind;
        expr->text = token_of(node).text;
        expr->pos = pos_of(node);
        expr->start = expr->pos;
        return expr;
    }
};

}  // namespace

bool citu_build_ast(const Token* tokens, const std::vector<ParseNode>& tree, Program& program)
{
    Builder builder(tokens, tree);
    return builder.build(program);
}
