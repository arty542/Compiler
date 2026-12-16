#ifndef CITU_TYPES_H
#define CITU_TYPES_H

/*
 * Citu's type rules: the range of each type, the type of a number, the type
 * of an addition and whether a value fits a variable. These functions only
 * calculate; the semantic analyzer decides what to report.
 */

#include "common/citu.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

/* The type of an expression and, for integer constants, its exact value.
   A type of SYMBOLS means the expression is invalid (an error was found). */
struct Value {
    Symbol type = SYMBOLS;
    std::optional<std::uint64_t> integer;
};

/* Smallest and largest value of an integer type (char counts as 0..255). */
std::pair<std::int64_t, std::int64_t> type_limits(Symbol type);

/* The smallest type that holds a non-negative constant, starting with int16. */
Symbol smallest_integer_type(std::uint64_t value);

/* Reads a number literal such as "42" or "2.5". On failure returns false and
   sets `problem` to the error message. */
bool literal_value(const std::string& text, Value& value, std::string& problem);

/* The value of left + right. Returns false if two constants add up to more
   than uint32 can hold; `result` is then invalid. */
bool add_values(const Value& left, const Value& right, Value& result);

/* The type in which two values of these types are compared: real if either
   is real, otherwise the smallest integer type that holds both ranges (or
   real when no integer type does). */
Symbol common_type(Symbol left, Symbol right);

/* Keeps an integer inside its type's range the way the machine does: by
   keeping only the low 8, 16 or 32 bits. Other types are returned unchanged. */
std::int64_t wrap_integer(std::int64_t value, Symbol type);

/* The shortest decimal spelling that reads back as exactly the same double,
   such as "2.5" for 2.5. */
std::string real_spelling(double value);

/* Whether `source` may be assigned to a variable of integer type `target`. */
bool value_fits(const Value& source, Symbol target);

#endif
