#include "codegen/tac_run.h"
#include "common/types.h"

#include <cstdint>
#include <cstdio>
#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace {

/* One runtime value. Integer types use `integer`; real uses `real`. */
struct RunValue {
    std::int64_t integer = 0;
    double real = 0.0;
};

std::string value_text(const RunValue& value, Symbol type)
{
    if (type != REAL) {
        return std::to_string(value.integer);
    }
    char text[64];
    std::snprintf(text, sizeof text, "%.17g", value.real);
    return text;
}

class Interpreter {
public:
    explicit Interpreter(const TacProgram& tac)
        : tac_(tac)
    {
    }

    /* Runs the program from its first instruction. Returns false if it takes
       more than step_limit steps, which usually means an endless loop. */
    bool run()
    {
        find_labels_and_variables();
        std::size_t steps = 0;
        for (std::size_t pc = 0; pc < tac_.code.size(); pc = execute(tac_.code[pc], pc)) {
            if (++steps > step_limit) {
                std::cerr << "Run error: the program did not finish within " << step_limit << " steps.\n";
                return false;
            }
        }
        return true;
    }

    void print(std::ostream& output) const
    {
        for (const Operand& variable : declared_) {
            output << variable.name << " : " << citu_symbol_names[variable.type] << " = "
                   << value_text(read(variable), variable.type) << '\n';
        }
    }

private:
    static constexpr std::size_t step_limit = 50000000;

    const TacProgram& tac_;
    std::map<std::string, std::size_t> labels_;  // Label name -> instruction index.
    std::map<std::string, RunValue> memory_;
    std::vector<Operand> declared_;

    RunValue read(const Operand& operand) const
    {
        if (operand.kind == OperandKind::Constant) {
            RunValue value;
            if (operand.type == REAL) {
                value.real = std::stod(operand.name);
            } else {
                value.integer = std::stoll(operand.name);
            }
            return value;
        }
        const auto slot = memory_.find(operand.name);
        return slot == memory_.end() ? RunValue{} : slot->second;
    }

    void write(const Operand& operand, RunValue value)
    {
        value.integer = wrap_integer(value.integer, operand.type);
        memory_[operand.name] = value;
    }

    /* Records every label and declared variable before the program runs, so a
       declaration inside a loop is listed once. */
    void find_labels_and_variables()
    {
        for (std::size_t i = 0; i < tac_.code.size(); ++i) {
            if (tac_.code[i].op == TacOp::Label) {
                labels_[tac_.code[i].label] = i;
            } else if (tac_.code[i].op == TacOp::Declare) {
                declared_.push_back(tac_.code[i].dest);
            }
        }
    }

    /* Executes one instruction and returns the index of the next one. */
    std::size_t execute(const TacInstr& instr, std::size_t pc)
    {
        switch (instr.op) {
            case TacOp::Declare:  // Storage exists for the whole run and starts at zero.
                break;
            case TacOp::Copy:
                write(instr.dest, read(instr.left));
                break;
            case TacOp::Convert:
                write(instr.dest, convert(read(instr.left), instr.dest.type));
                break;
            case TacOp::Add:
                write(instr.dest, add(read(instr.left), read(instr.right), instr.dest.type));
                break;
            case TacOp::Label:
                break;
            case TacOp::Goto:
                return labels_.at(instr.label);
            case TacOp::IfGoto:
                if (holds(instr)) {
                    return labels_.at(instr.label);
                }
                break;
        }
        return pc + 1;
    }

    bool holds(const TacInstr& instr) const
    {
        const RunValue left = read(instr.left);
        const RunValue right = read(instr.right);
        const bool real = instr.left.type == REAL;
        switch (instr.relation) {
            case Relation::Less: return real ? left.real < right.real : left.integer < right.integer;
            case Relation::GreaterEqual: return real ? left.real >= right.real : left.integer >= right.integer;
            case Relation::Equal: return real ? left.real == right.real : left.integer == right.integer;
            case Relation::NotEqual: return real ? left.real != right.real : left.integer != right.integer;
        }
        return false;
    }

    /* Widening keeps the value; an integer becomes a real with the same value. */
    static RunValue convert(RunValue value, Symbol type)
    {
        if (type == REAL) {
            value.real = static_cast<double>(value.integer);
        }
        return value;
    }

    static RunValue add(const RunValue& left, const RunValue& right, Symbol type)
    {
        RunValue sum;
        if (type == REAL) {
            sum.real = left.real + right.real;
        } else {
            sum.integer = left.integer + right.integer;
        }
        return sum;
    }
};

}  // namespace

int citu_run_tac(const TacProgram& tac, std::ostream& output)
{
    Interpreter interpreter(tac);
    if (!interpreter.run()) {
        return 1;
    }
    interpreter.print(output);
    return output ? 0 : 1;
}
