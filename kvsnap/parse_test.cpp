// parse_test.cpp: unit tests for parse.cpp. Provided. Do not change this file.
// Build:
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined parse.cpp parse_test.cpp -o parse_test

#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "parse.hpp"

static int failures = 0;

static void check(bool ok, const char* what) {
    if (!ok) {
        std::cerr << "FAILED: " << what << '\n';
        ++failures;
    }
}

static void test_parse_long() {
    check(parse_long("42") == 42L, "\"42\" -> 42");
    check(parse_long("-7") == -7L, "\"-7\" -> -7");
    check(parse_long("0") == 0L, "\"0\" -> 0");
    check(parse_long("65535") == 65535L, "\"65535\" -> 65535");

    check(!parse_long("").has_value(), "\"\" -> nullopt");
    check(!parse_long("42x").has_value(), "\"42x\" -> nullopt (leftover characters)");
    check(!parse_long("x42").has_value(), "\"x42\" -> nullopt");
    check(!parse_long(" 42").has_value(), "\" 42\" -> nullopt (no trimming here)");
    check(!parse_long("42 ").has_value(), "\"42 \" -> nullopt");
    check(!parse_long("+5").has_value(), "\"+5\" -> nullopt");
    check(!parse_long("-").has_value(), "\"-\" -> nullopt");
    check(!parse_long("99999999999999999999999").has_value(), "too big -> nullopt");

    // A view of part of a longer string: parse_long must stop at the view's end,
    // not at a '\0' (there isn't one there).
    std::string_view text = "123456";
    check(parse_long(text.substr(0, 3)) == 123L, "view \"123\" of \"123456\" -> 123");
}

static void test_to_lower() {
    check(to_lower("Port") == "port", "to_lower(\"Port\")");
    check(to_lower("MAX_KEYS") == "max_keys", "to_lower(\"MAX_KEYS\")");
    check(to_lower("already lower 123") == "already lower 123", "to_lower leaves the rest");
    check(to_lower("").empty(), "to_lower(\"\")");
}

static void test_split_lines() {
    std::vector<std::string_view> lines = split_lines("a b\n\nc\n");
    check(lines.size() == 3, "\"a b\\n\\nc\\n\" has 3 lines");
    check(lines.size() == 3 && lines[0] == "a b" && lines[1].empty() && lines[2] == "c",
          "lines are \"a b\", \"\", \"c\"");
    check(split_lines("x\ny").size() == 2, "last line without \\n still counts");
    check(split_lines("").empty(), "empty text has no lines");
}

int main() {
    test_parse_long();
    test_to_lower();
    test_split_lines();

    if (failures == 0) {
        std::cout << "All parse tests passed\n";
        return 0;
    }
    std::cout << failures << " parse test(s) failed\n";
    return 1;
}
