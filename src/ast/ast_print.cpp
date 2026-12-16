#include "ast/ast.h"

#include <string>

namespace {

std::string position_text(const SourcePos& pos)
{
    return "@" + std::to_string(pos.line) + ":" + std::to_string(pos.column);
}

/* Writes an expression on one line. Every addition gets parentheses, so the
   grouping chosen by the AST builder is visible. */
std::string expression_text(const Expr& expr)
{
    switch (expr.kind) {
        case ExprKind::Number:
            return expr.text;
        case ExprKind::Var:
            return expr.index ? expr.text + "[" + expression_text(*expr.index) + "]" : expr.text;
        case ExprKind::Add:
            return "(" + expression_text(*expr.left) + " + " + expression_text(*expr.right) + ")";
    }
    return "?";
}

std::string condition_text(const Condition& condition)
{
    const char* op = condition.op == CompareOp::Less ? " < " : " = ";
    return "(" + expression_text(*condition.left) + op + expression_text(*condition.right) + ")";
}

void print_block(const std::vector<Stmt>& body, int depth, std::ostream& output);

void print_statement(const Stmt& stmt, int depth, std::ostream& output)
{
    const std::string indent(static_cast<std::size_t>(depth) * 2, ' ');
    const std::string where = "  " + position_text(stmt.pos) + "\n";
    switch (stmt.kind) {
        case StmtKind::Declare:
            output << indent << "Declare " << citu_symbol_names[stmt.type] << ' ' << stmt.name << where;
            break;
        case StmtKind::Assign:
            output << indent << "Assign " << expression_text(*stmt.target) << " = "
                   << expression_text(*stmt.value) << where;
            break;
        case StmtKind::If:
            output << indent << "If " << condition_text(stmt.condition) << where;
            print_block(stmt.body, depth + 1, output);
            if (stmt.has_else) {
                output << indent << "Else\n";
                print_block(stmt.else_body, depth + 1, output);
            }
            break;
        case StmtKind::While:
            output << indent << "While " << condition_text(stmt.condition) << where;
            print_block(stmt.body, depth + 1, output);
            break;
        case StmtKind::Break:
            output << indent << "Break" << where;
            break;
    }
}

void print_block(const std::vector<Stmt>& body, int depth, std::ostream& output)
{
    for (const Stmt& stmt : body) {
        print_statement(stmt, depth, output);
    }
}

}  // namespace

void citu_print_ast(const Program& program, std::ostream& output)
{
    output << "Program\n";
    print_block(program.body, 1, output);
}
