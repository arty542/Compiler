#include "tac.h"
#include "types.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

/* The shortest decimal spelling that reads back as exactly the same double. */
std::string real_text(double value)
{
    char text[64];
    for (int precision = 1; precision <= 17; ++precision) {
        std::snprintf(text, sizeof text, "%.*g", precision, value);
        if (std::stod(text) == value) {
            break;
        }
    }
    return text;
}

/* A number's spelling in TAC. Leading zeros are removed so that assembly
   never reads them as octal, for example 007 becomes 7 and 02.50 becomes 2.5. */
std::string constant_text(const Expr& number)
{
    if (number.type == REAL) {
        return real_text(std::stod(number.text));
    }
    return std::to_string(std::stoull(number.text));
}

/* Turns the checked AST into TAC: every statement and every type of Citu. */
class TacGenerator {
public:
    TacGenerator(const SymbolTable& symbols, const CodegenOptions& options, TacProgram& tac)
        : symbols_(symbols), options_(options), tac_(tac)
    {
    }

    bool run(const Program& program)
    {
        gen_block(program.body);
        return true;
    }

private:
    const SymbolTable& symbols_;
    const CodegenOptions& options_;
    TacProgram& tac_;
    std::size_t temporary_ = 0;
    std::size_t label_ = 0;
    std::vector<std::string> loop_ends_;  // End label of each enclosing loop, innermost last.

    void emit(TacOp op, const Operand& dest, const Operand& left = {}, const Operand& right = {})
    {
        TacInstr instr;
        instr.op = op;
        instr.dest = dest;
        instr.left = left;
        instr.right = right;
        tac_.code.push_back(instr);
    }

    /* A declared variable is named after its declaration, such as x_1, so two
       variables named x in different blocks never share storage. */
    Operand variable(std::size_t declaration) const
    {
        const VariableInfo& info = symbols_.variables[declaration];
        return {OperandKind::Variable, info.name + "_" + std::to_string(declaration + 1), info.type};
    }

    std::string new_label()
    {
        return "L" + std::to_string(++label_);
    }

    void emit_label(const std::string& label)
    {
        TacInstr instr;
        instr.op = TacOp::Label;
        instr.label = label;
        tac_.code.push_back(instr);
    }

    void emit_goto(const std::string& label)
    {
        TacInstr instr;
        instr.op = TacOp::Goto;
        instr.label = label;
        tac_.code.push_back(instr);
    }

    Operand new_temporary(Symbol type)
    {
        return {OperandKind::Temporary, "%t" + std::to_string(++temporary_), type};
    }

    void gen_block(const std::vector<Stmt>& body)
    {
        for (const Stmt& stmt : body) {
            gen_statement(stmt);
        }
    }

    void gen_statement(const Stmt& stmt)
    {
        switch (stmt.kind) {
            case StmtKind::Declare:
                emit(TacOp::Declare, variable(stmt.declaration));
                break;
            case StmtKind::Assign:
                gen_assign(stmt);
                break;
            case StmtKind::If: gen_if(stmt); break;
            case StmtKind::While: gen_while(stmt); break;
            case StmtKind::Break: emit_goto(loop_ends_.back()); break;  // Semantic analysis checked a loop exists.
        }
    }

    /* agar (c) shro A khatam           ->  if not c goto end; A; end:
       agar (c) shro A magar B khatam   ->  if not c goto other; A; goto end;
                                            other: B; end:                     */
    void gen_if(const Stmt& stmt)
    {
        if (!stmt.has_else) {
            const std::string end = new_label();
            gen_jump_unless(stmt.condition, end);
            gen_block(stmt.body);
            emit_label(end);
            return;
        }
        const std::string other = new_label();
        const std::string end = new_label();
        gen_jump_unless(stmt.condition, other);
        gen_block(stmt.body);
        emit_goto(end);
        emit_label(other);
        gen_block(stmt.else_body);
        emit_label(end);
    }

    /* jabtak (c) shro A khatam  ->  top: if not c goto end; A; goto top; end:
       nikal inside A becomes "goto end" of the innermost loop. */
    void gen_while(const Stmt& stmt)
    {
        const std::string top = new_label();
        const std::string end = new_label();
        emit_label(top);
        gen_jump_unless(stmt.condition, end);
        loop_ends_.push_back(end);
        gen_block(stmt.body);
        loop_ends_.pop_back();
        emit_goto(top);
        emit_label(end);
    }

    /* Jumps to `label` when the condition is false. Both sides are compared
       in a common type, and the opposite relation is tested: "i < 5" jumps
       away when "i >= 5". */
    void gen_jump_unless(const Condition& condition, const std::string& label)
    {
        const Symbol type = common_type(condition.left->type, condition.right->type);
        TacInstr instr;
        instr.op = TacOp::IfGoto;
        instr.left = convert(gen_expression(*condition.left), type);
        instr.right = convert(gen_expression(*condition.right), type);
        instr.relation = condition.op == CompareOp::Less ? Relation::GreaterEqual : Relation::NotEqual;
        instr.label = label;
        tac_.code.push_back(instr);
    }

    void gen_assign(const Stmt& stmt)
    {
        const Operand target = variable(stmt.target->declaration);
        const Operand value = gen_expression(*stmt.value);
        if (options_.optimization_level >= 1 && write_result_directly(value, target)) {
            return;
        }
        if (value.type == target.type || value.kind == OperandKind::Constant) {
            emit(TacOp::Copy, target, retype(value, target.type));
        } else {
            emit(TacOp::Convert, target, value);
        }
    }

    /* -O1: when the value is the temporary computed by the instruction just
       emitted, that instruction writes into the variable instead, so
       "%t1 = a + b; x = %t1" becomes "x = a + b". */
    bool write_result_directly(const Operand& value, const Operand& target)
    {
        if (value.kind != OperandKind::Temporary || value.type != target.type || tac_.code.empty() ||
            tac_.code.back().dest.name != value.name) {
            return false;
        }
        tac_.code.back().dest = target;
        return true;
    }

    /* A constant takes on any type it fits; semantic analysis checked that it fits. */
    static Operand retype(Operand operand, Symbol type)
    {
        operand.type = type;
        return operand;
    }

    /* Returns `operand` as a value of `type`, widening it into a new temporary
       when it is a variable or temporary of a smaller type. */
    Operand convert(const Operand& operand, Symbol type)
    {
        if (operand.type == type || operand.kind == OperandKind::Constant) {
            return retype(operand, type);
        }
        const Operand result = new_temporary(type);
        emit(TacOp::Convert, result, operand);
        return result;
    }

    /* -O1: adds two constants while compiling, with the same arithmetic the
       program would use when it runs (the same wraparound, the same double
       addition), so "2 + 3" becomes the constant 5. */
    static Operand fold_addition(const Operand& left, const Operand& right, Symbol type)
    {
        std::string sum;
        if (type == REAL) {
            sum = real_text(std::stod(left.name) + std::stod(right.name));
        } else {
            sum = std::to_string(wrap_integer(std::stoll(left.name) + std::stoll(right.name), type));
        }
        return {OperandKind::Constant, sum, type};
    }

    /* Returns the operand that holds the expression's value. Both sides of an
       addition are first converted to the type semantic analysis chose for it. */
    Operand gen_expression(const Expr& expr)
    {
        switch (expr.kind) {
            case ExprKind::Number:
                return {OperandKind::Constant, constant_text(expr), expr.type};
            case ExprKind::Var:
                return variable(expr.declaration);
            case ExprKind::Add:
                break;
        }
        const Operand left = convert(gen_expression(*expr.left), expr.type);
        const Operand right = convert(gen_expression(*expr.right), expr.type);
        if (options_.optimization_level >= 1 && left.kind == OperandKind::Constant &&
            right.kind == OperandKind::Constant) {
            return fold_addition(left, right, expr.type);
        }
        const Operand result = new_temporary(expr.type);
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
