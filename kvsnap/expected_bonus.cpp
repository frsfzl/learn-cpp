// expected_bonus.cpp: the optional std::expected task (handout, Extra).
// std::expected is C++23, so this one file builds with -std=c++23:
//   g++ -std=c++23 -Wall -Wextra -g expected_bonus.cpp -o expected_bonus
//
// TODO (optional): write parse_port so that it returns the port on success and a message
// saying what was wrong on failure. Three different messages:
//   "empty", "not a number: <text>", "out of range: <number>"  (range is 1..65535)
// Then run it and check the output against the comments in main.

#include <charconv>
#include <expected>
#include <iostream>
#include <string>
#include <string_view>
#include <system_error>

std::expected<int, std::string> parse_port([[maybe_unused]] std::string_view text) {
    return std::unexpected(std::string{"not written yet"});
}

static void show(std::string_view text) {
    auto port = parse_port(text);
    if (port) {
        std::cout << "'" << text << "' -> port " << *port << '\n';
    } else {
        std::cout << "'" << text << "' -> error: " << port.error() << '\n';
    }
}

int main() {
    show("7000");    // '7000' -> port 7000
    show("");        // '' -> error: empty
    show("80x");     // '80x' -> error: not a number: 80x
    show("70000");   // '70000' -> error: out of range: 70000
    show("0");       // '0' -> error: out of range: 0
}
