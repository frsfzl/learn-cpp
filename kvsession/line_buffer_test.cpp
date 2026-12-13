// line_buffer_test.cpp: unit tests for LineBuffer. Provided. Do not change this file.
// Build:
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined line_buffer.cpp
//   line_buffer_test.cpp -o line_buffer_test

#include "line_buffer.hpp"

#include <iostream>
#include <string>

static int failures = 0;

static void check(bool ok, const char* what) {
    if (!ok) {
        std::cerr << "FAILED: " << what << '\n';
        ++failures;
    }
}

static void test_construct() {
    LineBuffer a{4};
    check(a.size() == 0, "new buffer is empty (size)");
    check(a.empty(), "new buffer is empty (empty)");
    check(a.capacity() == 4, "LineBuffer{4} has capacity 4");

    LineBuffer b;
    check(b.capacity() == LineBuffer::kDefaultCapacity, "default capacity is kDefaultCapacity");
    check(b.empty(), "default-constructed buffer is empty");

    LineBuffer c{0};
    check(c.capacity() == 1, "LineBuffer{0} has capacity 1");
}

static void test_append_growth() {
    LineBuffer buf{4};
    buf.append("ab");
    check(buf.size() == 2 && buf.capacity() == 4, "append 2 into capacity 4: no growth");
    check(buf.pending() == "ab", "pending after first append");

    buf.append("cd");
    check(buf.size() == 4 && buf.capacity() == 4, "exactly full: still no growth");

    buf.append("e");
    check(buf.size() == 5 && buf.capacity() == 8, "one byte over: capacity doubles to 8");
    check(buf.pending() == "abcde", "old bytes survive growth");

    buf.append("0123456789abcdefghij");  // 25 bytes needed: 8 -> 16 -> 32
    check(buf.size() == 25 && buf.capacity() == 32, "big append doubles more than once");
    check(buf.pending() == "abcde0123456789abcdefghij", "contents after big append");

    buf.append("");
    check(buf.size() == 25 && buf.capacity() == 32, "appending nothing changes nothing");

    LineBuffer one{0};
    one.append("xyz");
    check(one.capacity() == 4, "capacity 1 grows 1 -> 2 -> 4 for 3 bytes");
}

static void test_next_line() {
    LineBuffer buf{8};
    std::string line = "unchanged";

    check(!buf.next_line(line), "empty buffer has no line");
    check(line == "unchanged", "out is untouched when there is no line");

    buf.append("GET a");
    check(!buf.next_line(line), "no newline yet: no line");
    check(line == "unchanged", "out still untouched");
    check(buf.pending() == "GET a", "partial line stays in the buffer");

    buf.append("\nSET b 2\nDE");
    check(buf.next_line(line) && line == "GET a", "first line comes out");
    check(buf.pending() == "SET b 2\nDE", "first line and its newline are removed");
    check(buf.next_line(line) && line == "SET b 2", "second line comes out");
    check(!buf.next_line(line), "third line is incomplete");
    check(line == "SET b 2", "failed next_line leaves out alone");
    check(buf.pending() == "DE", "incomplete line is kept");

    buf.append("L c\n");
    check(buf.next_line(line) && line == "DEL c", "line split across appends is joined");
    check(buf.empty(), "buffer empty after taking every line");
    check(buf.capacity() == 16, "capacity never shrinks");
}

static void test_cr_and_empty_lines() {
    LineBuffer buf;
    std::string line;
    buf.append("GET a\r\n\n\r\nx\r\r\nend");

    check(buf.next_line(line) && line == "GET a", "\\r\\n: the \\r is removed too");
    check(buf.next_line(line) && line.empty(), "a bare \\n is an empty line");
    check(buf.next_line(line) && line.empty(), "a bare \\r\\n is an empty line");
    check(buf.next_line(line) && line == "x\r", "only ONE \\r before the \\n is removed");
    check(!buf.next_line(line), "'end' has no newline");
    check(buf.pending() == "end", "'end' is still pending");
}

static void test_byte_at_a_time() {
    LineBuffer buf{1};
    std::string expected_line(99, 'z');
    std::string line;
    int lines = 0;
    for (int i = 0; i < 100; ++i) {
        for (char c : expected_line) {
            buf.append(std::string_view{&c, 1});
        }
        buf.append("\n");
        while (buf.next_line(line)) {
            check(line == expected_line, "byte-at-a-time line content");
            ++lines;
        }
    }
    check(lines == 100, "byte-at-a-time gives 100 lines");
    check(buf.empty(), "byte-at-a-time leaves nothing pending");
    check(buf.capacity() == 128, "byte-at-a-time capacity is 128");
}

static void test_destructors_run() {
    check(LineBuffer::live_count() == 0, "no buffers alive at start of test");
    {
        LineBuffer a;
        check(LineBuffer::live_count() == 1, "one buffer alive");
        {
            LineBuffer b{3};
            LineBuffer c{100};
            check(LineBuffer::live_count() == 3, "three buffers alive");
        }
        check(LineBuffer::live_count() == 1, "inner scope ended: b and c destroyed");
    }
    check(LineBuffer::live_count() == 0, "outer scope ended: a destroyed");
}

int main() {
    test_construct();
    test_append_growth();
    test_next_line();
    test_cr_and_empty_lines();
    test_byte_at_a_time();
    test_destructors_run();

    if (failures == 0) {
        std::cout << "All LineBuffer tests passed\n";
        return 0;
    }
    std::cout << failures << " LineBuffer test(s) failed\n";
    return 1;
}
