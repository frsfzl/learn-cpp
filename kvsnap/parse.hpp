// parse.hpp: small text helpers used by the config, snapshot and journal readers.
// Provided. Do not change this file. parse.cpp has TODO 6 and a planted bug (TODO 7).
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// s without leading and trailing whitespace. A view into the same characters as s.
std::string_view trim(std::string_view s);

// The words of s, split at whitespace. Views into the same characters as s.
std::vector<std::string_view> split_words(std::string_view s);

// The lines of text, split at '\n'. The '\n' is not part of any line. A last line with no
// '\n' after it is still a line. Text that ends with '\n' has no empty line after it.
// Views into the same characters as text: text must stay alive and unchanged while the
// views are used.
std::vector<std::string_view> split_lines(std::string_view text);

// A copy of s with every ASCII letter in lower case.
std::string to_lower(std::string_view s);

// The whole of s as a base-10 long, or std::nullopt if s is not exactly that.
// "42" -> 42, "-7" -> -7. "", " 42", "42 ", "42x", "x", "+5" and numbers too large for a
// long all give std::nullopt. (TODO 6)
std::optional<long> parse_long(std::string_view s);
