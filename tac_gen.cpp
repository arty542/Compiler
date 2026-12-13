#include "tac.h"

#include <iostream>
#include <string>
#include <vector>

namespace {

/* Turns the checked AST into TAC. This version handles int16 declarations
   and assignments with additions only. */
class TacGenerator {
public:
    TacGenerator(const SymbolTable& symbols, const CodegenOptions& options, TacProgram& tac)
        : symbols_(symbols), options_(options), tac_(tac)
    {
    }

    bool run(const Program& program)
    {
        gen_block(program.body);
        return ok_;
    }

private:
    const SymbolTable& symbols_;
    const CodegenOptions& options_;
    TacProgram& tac_;
    std::size_t temporary_ = 0;
    bool ok_ = true;

    void unsupported(const Stmt& stmt)
    {
        std::cerr << "Code generation error at " << stmt.start.line << ':' << stmt.start.column
                  << ": this first version supports int16 declarations and updates only.\n";
        ok_ = false;
    }

    void emit(TacOp op, const Operand& dest, const Operand& left = {}, const Operand& right = {})
    {
        tac_.code.push_back({op, dest, left, right});
    }

    /* A declared variable is named after its declaration, such as x_1, so two
       variables named x in different blocks never share storage. */
    Operand variable(std::size_t declaration) const
    {
        const VariableInfo& info = symbols_.variables[declaration];
        return {OperandKind::Variable, info.name + "_" + std::to_string(declaration + 1), info.type};
    }

    Operand new_temporary(Symbol type)
    {
        return {OperandKind::Temporary, "%t" + std::to_string(++temporary_), type};
    }

    void gen_block(const std::vector<Stmt>& body)
    {
        for (const Stmt& stmt : body) {
            if (!ok_) {
                return;
            }
            gen_statement(stmt);
        }
    }

    void gen_statement(const Stmt& stmt)
    {
        if (stmt.kind == StmtKind::Declare && stmt.type == INT16) {
            emit(TacOp::Declare, variable(stmt.declaration));
        } else if (stmt.kind == StmtKind::Assign) {
            const Operand value = gen_expression(*stmt.value);
            emit(TacOp::Copy, variable(stmt.target->declaration), value);
        } else {
            unsupported(stmt);
        }
    }

    /* Returns the operand that holds the expression's value. */
    Operand gen_expression(const Expr& expr)
    {
        switch (expr.kind) {
            case ExprKind::Number:
                // Normalize decimal spelling so assembly never reads leading zeros as octal.
                return {OperandKind::Constant, std::to_string(std::stoull(expr.text)), INT16};
            case ExprKind::Var:
                return variable(expr.declaration);
            case ExprKind::Add:
                break;
        }
        const Operand left = gen_expression(*expr.left);
        const Operand right = gen_expression(*expr.right);
        const Operand result = new_temporary(INT16);
        emit(TacOp::Add, result, left, right);
        return result;
    }
};

}  // namespace

bool citu_generate_tac(const Program& program, const SymbolTable& symbols, const CodegenOptions& options,
                       TacProgram& tac)
{
    TacGenerator generator(symbols, options, tac);
    return generator.run(program);
}
