#include "citu.h"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <map>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

struct Value {
    Symbol type = SYMBOLS;
    std::optional<std::uint64_t> integer;
};

struct Declaration {
    std::size_t token_index;
    Symbol type;
    std::size_t scope;
};

std::pair<std::int64_t, std::int64_t> limits(Symbol type)
{
    switch (type) {
        case CHAR: return {0, 255};
        case INT16: return {-32768, 32767};
        case UINT16: return {0, 65535};
        case INT32: return {-2147483648LL, 2147483647};
        case UINT32: return {0, 4294967295LL};
        default: return {0, 0};
    }
}

Symbol integer_type(std::uint64_t value)
{
    if (value <= 32767) {
        return INT16;
    }
    if (value <= 65535) {
        return UINT16;
    }
    if (value <= 2147483647) {
        return INT32;
    }
    return UINT32;
}

std::pair<std::int64_t, std::int64_t> operand_range(const Value& value)
{
    if (value.integer) {
        const auto constant = static_cast<std::int64_t>(*value.integer);
        return {constant, constant};
    }
    return limits(value.type);
}

class Analyzer {
public:
    Analyzer(const Token* tokens, const std::vector<ParseNode>& tree)
        : tokens_(tokens), tree_(tree), values_(tree.size())
    {
    }

    int run(bool trace)
    {
        struct Visit {
            std::size_t node;
            bool leaving;
        };
        std::vector<Visit> pending{{0, false}};
        while (!pending.empty()) {
            const Visit visit = pending.back();
            pending.pop_back();
            if (visit.leaving) {
                leave(visit.node);
                continue;
            }
            enter(visit.node);
            pending.push_back({visit.node, true});
            const auto& children = tree_[visit.node].children;
            for (auto child = children.rbegin(); child != children.rend(); ++child) {
                pending.push_back({*child, false});
            }
        }

        if (errors_) {
            std::cerr << "Semantic analysis failed with " << errors_ << " error(s).\n";
            return 1;
        }
        if (trace) {
            std::cout << "\nSymbol table\nName | Type | Scope depth | Declaration\n";
            for (const Declaration& declaration : declarations_) {
                const Token& token = tokens_[declaration.token_index];
                std::cout << token.text << " | " << citu_symbol_names[declaration.type]
                          << " | " << declaration.scope << " | "
                          << token.line << ':' << token.column << '\n';
            }
        }
        std::cout << "Semantic analysis passed.\n";
        return std::cout ? 0 : 1;
    }

private:
    const Token* tokens_;
    const std::vector<ParseNode>& tree_;
    std::vector<Value> values_;
    std::vector<Declaration> declarations_;
    std::map<std::string, std::vector<std::size_t>> visible_;
    std::vector<std::vector<std::string>> scopes_;
    std::size_t loop_depth_ = 0;
    std::size_t errors_ = 0;

    void error(const Token& token, const std::string& message)
    {
        std::cerr << "Semantic error at " << token.line << ':' << token.column
                  << ": " << message << '\n';
        ++errors_;
    }

    void close_scope()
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

    void declare(std::size_t index)
    {
        const auto& children = tree_[index].children;
        const std::size_t token_index = tree_[children[1]].token_index;
        const Token& name = tokens_[token_index];
        const Symbol type = tree_[tree_[children[0]].children[0]].symbol;
        auto& definitions = visible_[name.text];
        if (!definitions.empty() && declarations_[definitions.back()].scope == scopes_.size()) {
            error(name, "'" + name.text + "' is already declared in this block.");
            return;
        }
        definitions.push_back(declarations_.size());
        declarations_.push_back({token_index, type, scopes_.size()});
        scopes_.back().push_back(name.text);
    }

    void enter(std::size_t index)
    {
        const ParseNode& node = tree_[index];
        if (node.symbol == SHRO) {
            scopes_.emplace_back();
        } else if (node.symbol == KHATAM) {
            close_scope();
        } else if (node.symbol == MAGAR) {
            close_scope();
            scopes_.emplace_back();
        } else if (node.symbol == S) {
            const Symbol first = tree_[node.children[0]].symbol;
            if (first == T) {
                declare(index);
            } else if (first == JABTAK) {
                ++loop_depth_;
            } else if (first == NIKAL && loop_depth_ == 0) {
                error(tokens_[node.token_index], "nikal requires an enclosing jabtak loop.");
            }
        }
    }

    Value literal(const Token& token)
    {
        try {
            if (token.text.find('.') != std::string::npos) {
                if (!std::isfinite(std::stod(token.text))) {
                    error(token, "real literal is outside the supported range.");
                    return {};
                }
                return {REAL, std::nullopt};
            }

            const auto number = std::stoull(token.text);
            if (number <= 4294967295ULL) {
                return {integer_type(number), number};
            }
        } catch (const std::out_of_range&) {
            // Report the same diagnostic for both conversion and language limits.
        }
        error(token, "numeric literal is outside the supported range.");
        return {};
    }

    Value add(Value left, Value right, const Token& location)
    {
        if (left.type == SYMBOLS || right.type == SYMBOLS) {
            return {};
        }
        if (left.type == REAL || right.type == REAL) {
            return {REAL, std::nullopt};
        }
        if (left.integer && right.integer) {
            const auto sum = *left.integer + *right.integer;
            if (sum > 4294967295ULL) {
                error(location, "constant addition exceeds uint32.");
                return {};
            }
            return {integer_type(sum), sum};
        }

        const auto left_range = operand_range(left);
        const auto right_range = operand_range(right);
        for (Symbol type : {INT16, UINT16, INT32, UINT32}) {
            const auto range = limits(type);
            if (range.first <= left_range.first && range.first <= right_range.first &&
                range.second >= left_range.second && range.second >= right_range.second) {
                return {type, std::nullopt};
            }
        }
        return {REAL, std::nullopt};
    }

    Value variable(std::size_t index)
    {
        const ParseNode& node = tree_[index];
        const Token& name = tokens_[node.token_index];
        const auto declaration = visible_.find(name.text);
        Value result;
        if (declaration == visible_.end()) {
            error(name, "'" + name.text + "' is used before a visible declaration.");
        } else {
            result.type = declarations_[declaration->second.back()].type;
        }

        const ParseNode& suffix = tree_[node.children[1]];
        if (!suffix.children.empty()) {
            const auto expression = suffix.children[1];
            if (values_[expression].type == REAL) {
                error(tokens_[tree_[expression].token_index], "an index must have an integer type.");
            }
            if (result.type != SYMBOLS) {
                error(name, "'" + name.text + "' is a scalar and cannot be indexed.");
                return {};
            }
        }
        return result;
    }

    void check_assignment(std::size_t index)
    {
        const auto& children = tree_[index].children;
        const Value target = values_[children[0]];
        const Value source = values_[children[2]];
        if (target.type == SYMBOLS || source.type == SYMBOLS || target.type == REAL) {
            return;
        }

        bool fits = false;
        const auto target_range = limits(target.type);
        if (source.integer) {
            fits = *source.integer <= static_cast<std::uint64_t>(target_range.second);
        } else if (source.type != REAL) {
            const auto source_range = limits(source.type);
            fits = source_range.first >= target_range.first &&
                   source_range.second <= target_range.second;
        }
        if (!fits) {
            const Token& name = tokens_[tree_[children[0]].token_index];
            error(name, "cannot assign " + std::string(citu_symbol_names[source.type]) +
                        " to " + citu_symbol_names[target.type] + " '" + name.text + "'.");
        }
    }

    void leave(std::size_t index)
    {
        const ParseNode& node = tree_[index];
        const auto& children = node.children;
        switch (node.symbol) {
            case NUM:
                values_[index] = literal(tokens_[node.token_index]);
                break;
            case V:
                values_[index] = variable(index);
                break;
            case F:
                values_[index] = values_[children[children.size() == 3 ? 1 : 0]];
                break;
            case E: {
                Value value = values_[children[0]];
                std::size_t tail = children[1];
                while (!tree_[tail].children.empty()) {
                    const auto& addition = tree_[tail];
                    value = add(value, values_[addition.children[1]],
                                tokens_[addition.token_index]);
                    tail = addition.children[2];
                }
                values_[index] = value;
                break;
            }
            case S:
                if (tree_[children[0]].symbol == V) {
                    check_assignment(index);
                } else if (tree_[children[0]].symbol == JABTAK) {
                    --loop_depth_;
                }
                break;
            default:
                break;
        }
    }
};

}  // namespace

int citu_analyze(const Token* tokens, const std::vector<ParseNode>& tree, bool trace)
{
    Analyzer analyzer(tokens, tree);
    return analyzer.run(trace);
}

