#include "semantic.h"

#include <iostream>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace {

/* The names visible at the current point of the program. Each block opens a
   scope; a name declared in an inner scope hides the same name outside it. */
class ScopeStack {
public:
    void open()
    {
        scopes_.emplace_back();
    }

    void close()
    {
        for (const std::string& name : scopes_.back()) {
            auto entry = visible_.find(name);
            entry->second.pop_back();
            if (entry->second.empty()) {
                visible_.erase(entry);
            }
        }
        scopes_.pop_back();
    }

    std::size_t depth() const
    {
        return scopes_.size();
    }

    /* Returns false if the name is already declared in the innermost scope. */
    bool declare(const std::string& name, std::size_t id)
    {
        auto& definitions = visible_[name];
        if (!definitions.empty() && definitions.back().second == depth()) {
            return false;
        }
        definitions.push_back({id, depth()});
        scopes_.back().push_back(name);
        return true;
    }

    /* Returns the declaration id the name refers to here, or no_declaration. */
    std::size_t find(const std::string& name) const
    {
        const auto entry = visible_.find(name);
        return entry == visible_.end() ? no_declaration : entry->second.back().first;
    }

private:
    // For each name: (declaration id, scope depth), innermost last.
    std::map<std::string, std::vector<std::pair<std::size_t, std::size_t>>> visible_;
    std::vector<std::vector<std::string>> scopes_;  // Names declared in each open scope.
};

class Checker {
public:
    explicit Checker(SymbolTable& symbols)
        : symbols_(symbols)
    {
    }

    std::size_t run(Program& program)
    {
        check_block(program.body);
        return errors_;
    }

private:
    SymbolTable& symbols_;
    ScopeStack scopes_;
    std::size_t loop_depth_ = 0;
    std::size_t errors_ = 0;

    void error(const SourcePos& pos, const std::string& message)
    {
        std::cerr << "Semantic error at " << pos.line << ':' << pos.column << ": " << message << '\n';
        ++errors_;
    }

    void check_block(std::vector<Stmt>& body)
    {
        scopes_.open();
        for (Stmt& stmt : body) {
            check_statement(stmt);
        }
        scopes_.close();
    }

    void check_statement(Stmt& stmt)
    {
        switch (stmt.kind) {
            case StmtKind::Declare: check_declare(stmt); break;
            case StmtKind::Assign: check_assign(stmt); break;
            case StmtKind::If: check_if(stmt); break;
            case StmtKind::While: check_while(stmt); break;
            case StmtKind::Break: check_break(stmt); break;
        }
    }

    void check_declare(Stmt& stmt)
    {
        const std::size_t id = symbols_.variables.size();
        if (!scopes_.declare(stmt.name, id)) {
            error(stmt.pos, "'" + stmt.name + "' is already declared in this block.");
            return;
        }
        symbols_.variables.push_back({stmt.name, stmt.type, scopes_.depth(), stmt.pos});
        stmt.declaration = id;
    }

    void check_assign(Stmt& stmt)
    {
        check_expression(*stmt.target);
        check_expression(*stmt.value);
    }

    void check_if(Stmt& stmt)
    {
        check_condition(stmt.condition);
        check_block(stmt.body);
        if (stmt.has_else) {
            check_block(stmt.else_body);
        }
    }

    void check_while(Stmt& stmt)
    {
        ++loop_depth_;
        check_condition(stmt.condition);
        check_block(stmt.body);
        --loop_depth_;
    }

    void check_break(const Stmt& stmt)
    {
        if (loop_depth_ == 0) {
            error(stmt.pos, "nikal requires an enclosing jabtak loop.");
        }
    }

    void check_condition(Condition& condition)
    {
        check_expression(*condition.left);
        check_expression(*condition.right);
    }

    void check_expression(Expr& expr)
    {
        switch (expr.kind) {
            case ExprKind::Number:
                break;
            case ExprKind::Var:
                check_variable(expr);
                break;
            case ExprKind::Add:
                check_expression(*expr.left);
                check_expression(*expr.right);
                break;
        }
    }

    /* The index is checked first, matching the order of the earlier analyzer. */
    void check_variable(Expr& expr)
    {
        if (expr.index) {
            check_expression(*expr.index);
        }
        expr.declaration = scopes_.find(expr.text);
        if (expr.declaration == no_declaration) {
            error(expr.pos, "'" + expr.text + "' is used before a visible declaration.");
        }
    }
};

}  // namespace

std::size_t citu_check_program(Program& program, SymbolTable& symbols)
{
    Checker checker(symbols);
    return checker.run(program);
}

void citu_print_symbol_table(const SymbolTable& symbols, std::ostream& output)
{
    output << "\nSymbol table\nName | Type | Scope depth | Declaration\n";
    for (const VariableInfo& variable : symbols.variables) {
        output << variable.name << " | " << citu_symbol_names[variable.type] << " | "
               << variable.scope_depth << " | " << variable.pos.line << ':' << variable.pos.column << '\n';
    }
}
