// strutil.cpp: string helpers for the key-value store (topic 3 exercise).
//
// Implement every function declared in strutil.h. Read the comment above each
// declaration there: it is the spec. Test with strutil_test.cpp (see HANDOUT.md).
//
// The bodies below are placeholders so the file compiles. Replace each one.

#include "strutil.h"

#include <cctype>
#include <charconv>  // std::from_chars, for parse_int
#include <system_error>

// Provided. True for the whitespace characters this program cares about.
// 'static' works like in C: this helper is private to this .cpp file.
// [[maybe_unused]] silences the "unused function" warning until you use it. Delete it then.
static bool is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

// TODO 1: trim. Shrink the view from both ends. Do not create a std::string.
std::string_view trim(std::string_view s) {
    while (!s.empty() && is_space(s.front())) {
        s.remove_prefix(1);
    }
    while (!s.empty() && is_space(s.back())) {
        s.remove_suffix(1);
    }
    return s;
}

// TODO 2: next_token. Note that rest is passed by reference: you must update it.
std::string_view next_token(std::string_view& rest) {
    std::string_view s = rest;
    std::size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
        rest = "";
        return "";
    }
    std::size_t end = s.find_first_of(" \t\r\n", start);
    if (end == std::string::npos) {
        end = s.size();
    }
    s = rest.substr(start, end - start);
    rest.remove_prefix(end);
    return s;
}

// TODO 3: to_upper. This one returns a std::string, because it creates new characters.
std::string to_upper(std::string_view s) {
    std::string out = "";
    for (char ch : s) {
        if (ch >= 'a' && ch <= 'z') {
            out += ch - 'a' + 'A';
        } else {
            out += ch;
        }
    }
    return out;
}

// TODO 4: parse_int. Use std::from_chars (see the lesson). No std::stoi, no atoi.
bool parse_int(std::string_view s, int& out) {
    const char* first = s.data();
    const char* last = s.data() + s.size();
    int value = 0;
    std::from_chars_result r = std::from_chars(first, last, value);
    if (r.ec == std::errc() && r.ptr == last) {
        out = value;
        return true;
    }
    return false;
}

// TODO 5: is_valid_key.
bool is_valid_key(std::string_view key) {
    if (key.empty() || key.size() > 32) {
        return false;
    }
    for (char ch : key) {
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
              ch == '_' || ch == ':')) {
            return false;
        }
    }
    return true;
}
