// strutil.h: small string helpers for the key-value store.
// Provided. Do not change this file. You implement these in strutil.cpp.
#pragma once

#include <string>
#include <string_view>

// Returns s without leading and trailing whitespace (space, '\t', '\r', '\n').
// The result is a view of the same characters as s. Nothing is copied.
// Example: trim("  hi there \r") returns "hi there".
std::string_view trim(std::string_view s);

// Splits the first whitespace-separated word off the front of rest and returns it.
// rest is updated to start just after that word.
// Returns an empty view (and leaves rest empty) when rest has no more words.
// Example: with rest = "  SET key  some value", next_token(rest) returns "SET"
//          and rest becomes " key  some value".
std::string_view next_token(std::string_view& rest);

// Returns an upper-case copy of s. Only the ASCII letters a-z change.
std::string to_upper(std::string_view s);

// Parses ALL of s as a base-10 int with an optional leading '-'.
// On success, stores the number in out and returns true.
// Returns false, leaving out unchanged, if s is empty, contains anything else
// (including spaces or a leading '+'), or the number does not fit in an int.
bool parse_int(std::string_view s, int& out);

// A valid key is 1 to 32 characters long, and every character is an ASCII
// letter, a digit, '_' or ':'.  Examples: "visits", "user:1:name".
bool is_valid_key(std::string_view key);
