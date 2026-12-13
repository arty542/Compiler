#include "codegen.h"

#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

namespace {

enum class Operation { Declare, Copy, Add };

struct Instruction {
    Operation operation;
    std::string target;
    std::string left;
    std::string right;
    Symbol type = SYMBOLS;  // Declare: the variable's type.
};

/* Turns the checked AST into a list of TAC instructions. This first version
   handles int16 declarations and assignments with additions only. */
class TacGenerator {
public:
    explicit TacGenerator(const SymbolTable& symbols)
        : symbols_(symbols)
    {
    }

    bool run(const Program& program)
    {
        gen_block(program.body);
        return ok_;
    }

    const std::vector<Instruction>& instructions() const
    {
        return instructions_;
    }

private:
    const SymbolTable& symbols_;
    std::vector<Instruction> instructions_;
    std::size_t temporary_ = 0;
    bool ok_ = true;

    void unsupported(const Stmt& stmt)
    {
        std::cerr << "Code generation error at " << stmt.start.line << ':' << stmt.start.column
                  << ": this first version supports int16 declarations and updates only.\n";
        ok_ = false;
    }

    /* The TAC name of a declared variable: its source name and its declaration
       number, such as x_1. Two variables named x in different blocks therefore
       never share storage. */
    std::string variable_name(std::size_t declaration) const
    {
        return symbols_.variables[declaration].name + "_" + std::to_string(declaration + 1);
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
            instructions_.push_back({Operation::Declare, variable_name(stmt.declaration), {}, {}, stmt.type});
        } else if (stmt.kind == StmtKind::Assign) {
            const std::string value = gen_expression(*stmt.value);
            instructions_.push_back({Operation::Copy, variable_name(stmt.target->declaration), value, {}});
        } else {
            unsupported(stmt);
        }
    }

    /* Returns the operand that holds the expression's value: a number, a
       variable name or a new temporary such as %t1. */
    std::string gen_expression(const Expr& expr)
    {
        switch (expr.kind) {
            case ExprKind::Number:
                // Normalize decimal spelling so assembly never reads leading zeros as octal.
                return std::to_string(std::stoull(expr.text));
            case ExprKind::Var:
                return variable_name(expr.declaration);
            case ExprKind::Add:
                break;
        }
        const std::string left = gen_expression(*expr.left);
        const std::string right = gen_expression(*expr.right);
        const std::string target = "%t" + std::to_string(++temporary_);
        instructions_.push_back({Operation::Add, target, left, right});
        return target;
    }
};

std::string storage_name(const std::string& operand)
{
    if (operand.front() == '%') {
        return "citu_" + operand.substr(1);
    }
    return "citu_var_" + operand;
}

void load(std::ostream& output, const std::string& operand, const char* reg)
{
    output << "    mov " << reg << ", ";
    if (operand.front() >= '0' && operand.front() <= '9') {
        output << operand;
    } else {
        output << "WORD PTR [rip + " << storage_name(operand) << ']';
    }
    output << '\n';
}

void write_tac(std::ostream& output, const std::vector<Instruction>& instructions)
{
    for (const Instruction& instruction : instructions) {
        if (instruction.operation == Operation::Declare) {
            output << "var " << instruction.target << " : " << citu_symbol_names[instruction.type] << '\n';
        } else {
            output << instruction.target << " = " << instruction.left;
            if (instruction.operation == Operation::Add) {
                output << " + " << instruction.right;
            }
            output << '\n';
        }
    }
}

void write_assembly(std::ostream& output, const std::vector<Instruction>& instructions)
{
    output << ".intel_syntax noprefix\n.data\n";
    for (const Instruction& instruction : instructions) {
        if (instruction.operation == Operation::Copy) {
            continue;
        }
        const std::string name = storage_name(instruction.target);
        if (instruction.operation == Operation::Declare) {
            output << ".globl " << name << '\n';
        }
        output << ".balign 2\n" << name << ":\n    .word 0\n";
    }

    output << ".text\n.globl main\nmain:\n";
    for (const Instruction& instruction : instructions) {
        if (instruction.operation == Operation::Declare) {
            continue;
        }
        load(output, instruction.left, "ax");
        if (instruction.operation == Operation::Add) {
            load(output, instruction.right, "dx");
            output << "    add ax, dx\n";
        }
        output << "    mov WORD PTR [rip + " << storage_name(instruction.target) << "], ax\n";
    }
    output << "    xor eax, eax\n    ret\n";
}

bool write_text_file(const std::string& path, const std::string& text)
{
    std::ofstream file(path, std::ios::binary);
    if (!file) {
        std::cerr << "Cannot open generated output files.\n";
        return false;
    }
    file << text;
    file.close();
    if (!file) {
        std::cerr << "Cannot write generated output files.\n";
        return false;
    }
    return true;
}

}  // namespace

int citu_generate(const Program& program, const SymbolTable& symbols, const std::string& source_path)
{
    TacGenerator generator(symbols);
    if (!generator.run(program)) {
        return 1;
    }
    std::ostringstream tac;
    std::ostringstream assembly;
    write_tac(tac, generator.instructions());
    write_assembly(assembly, generator.instructions());

    const std::string tac_path = source_path + ".tac";
    const std::string assembly_path = source_path + ".s";
    if (!write_text_file(tac_path, tac.str()) || !write_text_file(assembly_path, assembly.str())) {
        return 1;
    }
    std::cout << "TAC written to " << tac_path << '\n'
              << "Assembly written to " << assembly_path << '\n';
    return std::cout ? 0 : 1;
}
