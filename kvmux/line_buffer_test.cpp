// line_buffer_test.cpp: unit tests for LineBuffer and Connection. Provided. Do not change
// this file. Needs your ByteBuffer (Part B) and Fd (Part A).
// Build (from this folder):
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined fd.cpp byte_buffer.cpp line_buffer.cpp line_buffer_test.cpp -o line_buffer_test

#include <iostream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "connection.hpp"
#include "line_buffer.hpp"

static int failures = 0;

static void check(bool ok, const char* what) {
    if (!ok) {
        std::cerr << "FAILED: " << what << '\n';
        ++failures;
    }
}

// TODO 6. A LineBuffer is just a ByteBuffer with line-splitting functions on top, so moving
// one should be exactly as cheap and as safe as moving a ByteBuffer. And a Connection holds a
// LineBuffer, so the same goes for Connection, which lives in a std::vector in kvmux.
static_assert(std::is_nothrow_move_constructible_v<LineBuffer>,
              "moving a LineBuffer must be noexcept (it's just a ByteBuffer inside)");
static_assert(std::is_nothrow_move_assignable_v<LineBuffer>,
              "move-assigning a LineBuffer must be noexcept");
static_assert(std::is_nothrow_move_constructible_v<Connection>,
              "moving a Connection must be noexcept, or std::vector<Connection> can't grow safely");
static_assert(std::is_nothrow_move_assignable_v<Connection>,
              "move-assigning a Connection must be noexcept (disconnect relies on it)");
static_assert(!std::is_copy_constructible_v<Connection>,
              "a Connection can't be copied: its Fd can't be");

static void test_lines() {
    LineBuffer b;
    check(!b.next_line() && b.pending() == 0, "empty buffer: no line");

    b.feed("SET a");
    check(!b.next_line(), "partial line: no line yet");
    check(b.pending() == 5, "partial line stays buffered");

    b.feed(" 1\n");
    auto line = b.next_line();
    check(line && *line == "SET a 1", "line completed by the next feed");
    check(b.pending() == 0 && !b.next_line(), "nothing left after the only line");
}

static void test_several_lines_in_one_feed() {
    // One read from a client often holds several lines. This is the case TODO 7's silent
    // bug gets wrong.
    LineBuffer b;
    b.feed("GET a\nSET bb 22\nDEL c\nSIZ");
    auto first = b.next_line();
    check(first && *first == "GET a", "first of several lines");
    auto second = b.next_line();
    check(second && *second == "SET bb 22", "second of several lines");
    auto third = b.next_line();
    check(third && *third == "DEL c", "third of several lines");
    check(!b.next_line() && b.pending() == 3, "the partial fourth line stays buffered");
    b.feed("E\n");
    auto fourth = b.next_line();
    check(fourth && *fourth == "SIZE", "fourth line, completed later");
}

static void test_crlf_and_blank() {
    LineBuffer b;
    b.feed("one\r\n\ntwo\r\r\n");
    auto one = b.next_line();
    check(one && *one == "one", "\\r\\n: the \\r is removed");
    auto blank = b.next_line();
    check(blank && blank->empty(), "an empty line is still a line");
    auto two = b.next_line();
    check(two && *two == "two\r", "only ONE \\r before the \\n is removed");
}

static void test_overlong() {
    LineBuffer b;
    b.feed(std::string(LineBuffer::kMaxLine, 'x'));
    check(!b.overlong(), "exactly kMaxLine bytes is allowed");
    b.feed("x");
    check(b.overlong(), "kMaxLine + 1 bytes with no newline is overlong");
    b.feed("\n");
    check(!b.overlong(), "not overlong once a newline has arrived");
    auto line = b.next_line();
    check(line && line->size() == LineBuffer::kMaxLine + 1, "the long line is still returned");
}

static void test_moves_dont_copy() {
    LineBuffer a;
    a.feed("half a li");
    long before = ByteBuffer::allocation_count();
    LineBuffer b{std::move(a)};
    check(ByteBuffer::allocation_count() == before, "moving a LineBuffer allocates nothing");
    check(b.pending() == 9, "the moved-to LineBuffer has the bytes");
    check(a.pending() == 0, "the moved-from LineBuffer is empty (ByteBuffer's moved-from state)");
    b.feed("ne\n");
    auto line = b.next_line();
    check(line && *line == "half a line", "the moved-to LineBuffer carries on");

    std::vector<LineBuffer> many(3);
    for (LineBuffer& lb : many) {
        lb.feed("pending bytes");
    }
    before = ByteBuffer::allocation_count();
    for (int i = 0; i < 30; ++i) {
        many.emplace_back();  // regrows several times
    }
    check(ByteBuffer::allocation_count() == before, "a growing vector<LineBuffer> never copies");
}

int main() {
    test_lines();
    test_several_lines_in_one_feed();
    test_crlf_and_blank();
    test_overlong();
    test_moves_dont_copy();

    if (failures == 0) {
        std::cout << "All LineBuffer tests passed\n";
        return 0;
    }
    std::cout << failures << " LineBuffer test(s) failed\n";
    return 1;
}
