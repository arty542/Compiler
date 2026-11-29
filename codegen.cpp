#include "citu.h"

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
};

bool supported(const Token* tokens, const std::vector<ParseNode>& tree)
{
    for (const ParseNode& node : tree) {
        if (node.symbol != S) {
            continue;
        }
        const Symbol first = tree[node.children[0]].symbol;
        const bool declaration = first == T;
        if (declaration && tree[tree[node.children[0]].children[0]].symbol == INT16) {
            continue;
        }
        if (first == V) {
            continue;
        }
        const Token& token = tokens[node.token_index];
        std::cerr << "Code generation error at " << token.line << ':' << token.column
                  << ": this first version supports int16 declarations and updates only.\n";
        return false;
    }
    return true;
}

std::vector<Instruction> make_tac(const Token* tokens, const std::vector<ParseNode>& tree)
{
    struct Visit {
        std::size_t node;
        bool leaving;
    };
    std::vector<Instruction> instructions;
    std::vector<std::string> operands(tree.size());
    std::vector<Visit> pending{{0, false}};
    std::size_t temporary = 0;

    while (!pending.empty()) {
        const Visit visit = pending.back();
        pending.pop_back();
        const ParseNode& node = tree[visit.node];
        const auto& children = node.children;

        if (!visit.leaving) {
            pending.push_back({visit.node, true});
            for (auto child = children.rbegin(); child != children.rend(); ++child) {
                pending.push_back({*child, false});
            }
            continue;
        }

        switch (node.symbol) {
            case NUM:
                // Normalize decimal spelling so assembly never interprets leading zeros as octal.
                operands[visit.node] = std::to_string(std::stoull(tokens[node.token_index].text));
                break;
            case V:
                operands[visit.node] = tokens[node.token_index].text;
                break;
            case F:
                operands[visit.node] = operands[children[children.size() == 3 ? 1 : 0]];
                break;
            case E: {
                std::string result = operands[children[0]];
                std::size_t tail = children[1];
                while (!tree[tail].children.empty()) {
                    const auto& addition = tree[tail].children;
                    const std::string target = "%t" + std::to_string(++temporary);
                    instructions.push_back({Operation::Add, target, result, operands[addition[1]]});
                    result = target;
                    tail = addition[2];
                }
                operands[visit.node] = result;
                break;
            }
            case S:
                if (tree[children[0]].symbol == T) {
                    const auto& name = tokens[tree[children[1]].token_index].text;
                    instructions.push_back({Operation::Declare, name, {}, {}});
                } else {
                    instructions.push_back({
                        Operation::Copy, operands[children[0]], operands[children[2]], {}});
                }
                break;
            default:
                break;
        }
    }
    return instructions;
}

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
            output << "var " << instruction.target << " : int16\n";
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

}  // namespace

int citu_generate(const Token* tokens, const std::vector<ParseNode>& tree,
                  const std::string& source_path)
{
    if (!supported(tokens, tree)) {
        return 1;
    }
    const auto instructions = make_tac(tokens, tree);
    std::ostringstream tac;
    std::ostringstream assembly;
    write_tac(tac, instructions);
    write_assembly(assembly, instructions);

    const std::string tac_path = source_path + ".tac";
    const std::string assembly_path = source_path + ".s";
    std::ofstream tac_file(tac_path, std::ios::binary);
    std::ofstream assembly_file(assembly_path, std::ios::binary);
    if (!tac_file || !assembly_file) {
        std::cerr << "Cannot open generated output files.\n";
        return 1;
    }
    tac_file << tac.str();
    assembly_file << assembly.str();
    tac_file.close();
    assembly_file.close();
    if (!tac_file || !assembly_file) {
        std::cerr << "Cannot write generated output files.\n";
        return 1;
    }

    std::cout << "TAC written to " << tac_path << '\n'
              << "Assembly written to " << assembly_path << '\n';
    return std::cout ? 0 : 1;
}
