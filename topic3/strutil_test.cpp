// strutil_test.cpp: unit tests for strutil.cpp. Provided. Do not change.
//
// Build and run:
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined strutil.cpp strutil_test.cpp -o strutil_test
//   ./strutil_test
//
// Each CHECK prints the failing line and keeps going, so you see every failure at once.

#include <iostream>
#include <string>
#include <string_view>

#include "strutil.h"

static int failures = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::cerr << "FAILED line " << __LINE__ << ": " << #cond << '\n'; \
            ++failures;                                                        \
        }                                                                      \
    } while (0)

static void test_trim() {
    CHECK(trim("hello") == "hello");
    CHECK(trim("  hello") == "hello");
    CHECK(trim("hello  ") == "hello");
    CHECK(trim(" \t hello world \r\n") == "hello world");
    CHECK(trim("") == "");
    CHECK(trim("   ") == "");
    CHECK(trim("\r") == "");

    // trim must not copy: the result points into the original characters.
    std::string s = "  abc  ";
    std::string_view t = trim(s);
    CHECK(t.data() == s.data() + 2);
    CHECK(t.size() == 3);
}

static void test_next_token() {
    std::string_view rest = "  SET key  some value";
    CHECK(next_token(rest) == "SET");
    CHECK(rest == " key  some value");
    CHECK(next_token(rest) == "key");
    CHECK(rest == "  some value");
    CHECK(next_token(rest) == "some");
    CHECK(next_token(rest) == "value");
    CHECK(rest.empty());
    CHECK(next_token(rest).empty());
    CHECK(rest.empty());

    std::string_view blanks = " \t ";
    CHECK(next_token(blanks).empty());
    CHECK(blanks.empty());

    std::string_view one = "GET";
    CHECK(next_token(one) == "GET");
    CHECK(one.empty());

    std::string_view tabs = "a\tb";
    CHECK(next_token(tabs) == "a");
    CHECK(next_token(tabs) == "b");
}

static void test_to_upper() {
    CHECK(to_upper("set") == "SET");
    CHECK(to_upper("Get") == "GET");
    CHECK(to_upper("user:1_x") == "USER:1_X");
    CHECK(to_upper("") == "");
}

static void test_parse_int() {
    int n = 99;
    CHECK(parse_int("42", n) && n == 42);
    CHECK(parse_int("-7", n) && n == -7);
    CHECK(parse_int("0", n) && n == 0);
    CHECK(parse_int("2147483647", n) && n == 2147483647);

    n = 99;
    CHECK(!parse_int("", n));
    CHECK(!parse_int("abc", n));
    CHECK(!parse_int("12abc", n));
    CHECK(!parse_int(" 12", n));
    CHECK(!parse_int("12 ", n));
    CHECK(!parse_int("+4", n));
    CHECK(!parse_int("-", n));
    CHECK(!parse_int("2147483648", n));
    CHECK(!parse_int("99999999999999999999", n));
    CHECK(n == 99);  // failed parses must leave n alone

    // parse_int must look only at the characters inside the view, not up to a '\0'.
    std::string_view part = std::string_view{"12345"}.substr(0, 2);
    CHECK(parse_int(part, n) && n == 12);
}

static void test_is_valid_key() {
    CHECK(is_valid_key("visits"));
    CHECK(is_valid_key("user:1:name"));
    CHECK(is_valid_key("A_b_9"));
    CHECK(is_valid_key("abcdefghijklmnopqrstuvwxyz:12345"));    // 32 chars
    CHECK(!is_valid_key("abcdefghijklmnopqrstuvwxyz:123456"));  // 33 chars
    CHECK(!is_valid_key(""));
    CHECK(!is_valid_key("bad-key"));
    CHECK(!is_valid_key("has space"));
    CHECK(!is_valid_key("caf\xc3\xa9"));  // non-ASCII bytes
}

int main() {
    test_trim();
    test_next_token();
    test_to_upper();
    test_parse_int();
    test_is_valid_key();
    if (failures == 0) {
        std::cout << "All strutil tests passed\n";
        return 0;
    }
    std::cout << failures << " check(s) failed\n";
    return 1;
}
