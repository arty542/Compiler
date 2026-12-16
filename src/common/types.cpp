#include "common/types.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace {

constexpr std::uint64_t uint32_max = 4294967295ULL;

std::pair<std::int64_t, std::int64_t> operand_range(const Value& value)
{
    if (value.integer) {
        const auto constant = static_cast<std::int64_t>(*value.integer);
        return {constant, constant};
    }
    return type_limits(value.type);
}

/* The smallest of int16, uint16, int32 and uint32 whose range covers both
   operand ranges, or real if none does. */
Symbol covering_type(const Value& left, const Value& right)
{
    const auto left_range = operand_range(left);
    const auto right_range = operand_range(right);
    for (Symbol type : {INT16, UINT16, INT32, UINT32}) {
        const auto range = type_limits(type);
        if (range.first <= left_range.first && range.first <= right_range.first &&
            range.second >= left_range.second && range.second >= right_range.second) {
            return type;
        }
    }
    return REAL;
}

}  // namespace

std::pair<std::int64_t, std::int64_t> type_limits(Symbol type)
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

Symbol smallest_integer_type(std::uint64_t value)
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

bool literal_value(const std::string& text, Value& value, std::string& problem)
{
    value = {};
    try {
        if (text.find('.') != std::string::npos) {
            if (!std::isfinite(std::stod(text))) {
                problem = "real literal is outside the supported range.";
                return false;
            }
            value.type = REAL;
            return true;
        }
        const auto number = std::stoull(text);
        if (number <= uint32_max) {
            value = {smallest_integer_type(number), number};
            return true;
        }
    } catch (const std::out_of_range&) {
        // Too large for the conversion: reported like any other out-of-range number.
    }
    problem = "numeric literal is outside the supported range.";
    return false;
}

bool add_values(const Value& left, const Value& right, Value& result)
{
    result = {};
    if (left.type == SYMBOLS || right.type == SYMBOLS) {
        return true;  // An operand is already invalid and was reported.
    }
    if (left.type == REAL || right.type == REAL) {
        result.type = REAL;
        return true;
    }
    if (left.integer && right.integer) {
        const auto sum = *left.integer + *right.integer;
        if (sum > uint32_max) {
            return false;
        }
        result = {smallest_integer_type(sum), sum};
        return true;
    }
    result.type = covering_type(left, right);
    return true;
}

std::int64_t wrap_integer(std::int64_t value, Symbol type)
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

std::string real_spelling(double value)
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

Symbol common_type(Symbol left, Symbol right)
{
    if (left == REAL || right == REAL) {
        return REAL;
    }
    return covering_type({left, std::nullopt}, {right, std::nullopt});
}

bool value_fits(const Value& source, Symbol target)
{
    const auto target_range = type_limits(target);
    if (source.integer) {
        return *source.integer <= static_cast<std::uint64_t>(target_range.second);
    }
    if (source.type == REAL) {
        return false;
    }
    const auto source_range = type_limits(source.type);
    return source_range.first >= target_range.first && source_range.second <= target_range.second;
}
