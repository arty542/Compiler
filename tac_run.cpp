#include "tac_run.h"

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

/* Keeps an integer inside its type's range the way the machine does: by
   keeping only the low 8, 16 or 32 bits. */
std::int64_t wrap(std::int64_t value, Symbol type)
{
    switch (type) {
        case CHAR: return static_cast<std::uint8_t>(value);
        case INT16: return static_cast<std::int16_t>(static_cast<std::uint16_t>(value));
        case UINT16: return static_cast<std::uint16_t>(value);
        case INT32: return static_cast<std::int32_t>(static_cast<std::uint32_t>(value));
        case UINT32: return static_cast<std::uint32_t>(value);
        default: return value;
    }
}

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

    bool run()
    {
        for (std::size_t pc = 0; pc < tac_.code.size(); ++pc) {
            execute(tac_.code[pc]);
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
    const TacProgram& tac_;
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
        value.integer = wrap(value.integer, operand.type);
        memory_[operand.name] = value;
    }

    void execute(const TacInstr& instr)
    {
        switch (instr.op) {
            case TacOp::Declare:
                declared_.push_back(instr.dest);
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
        }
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
