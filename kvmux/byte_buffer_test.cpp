// byte_buffer_test.cpp: unit tests for your ByteBuffer. Provided. Do not change this file.
// Read it as part of the spec: it shows every way the class gets used.
// Build (from this folder):
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined byte_buffer.cpp byte_buffer_test.cpp -o byte_buffer_test
// ASan also checks for leaks when the program exits, so a missing delete[] shows up here.

#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "byte_buffer.hpp"

static int failures = 0;

static void check(bool ok, const char* what) {
    if (!ok) {
        std::cerr << "FAILED: " << what << '\n';
        ++failures;
    }
}

// Runs one test. A test that throws counts as a failure, and the other tests still run.
static void run(void (*test)(), const char* name) {
    try {
        test();
    } catch (const std::exception& e) {
        std::cerr << "FAILED: " << name << " threw an exception: " << e.what() << '\n';
        ++failures;
    }
}

// The handout's design requirements, checked at compile time.
static_assert(std::is_copy_constructible_v<ByteBuffer>, "ByteBuffer must be copyable");
static_assert(std::is_copy_assignable_v<ByteBuffer>, "ByteBuffer must be copy-assignable");
static_assert(std::is_nothrow_move_constructible_v<ByteBuffer>,
              "moving a ByteBuffer must be noexcept (lesson section 9)");
static_assert(std::is_nothrow_move_assignable_v<ByteBuffer>,
              "move-assigning a ByteBuffer must be noexcept");
static_assert(std::is_nothrow_default_constructible_v<ByteBuffer>,
              "an empty ByteBuffer allocates nothing, so making one can't fail");
static_assert(!std::is_convertible_v<std::string_view, ByteBuffer>,
              "a string_view must not silently become a ByteBuffer");
static_assert(std::is_nothrow_destructible_v<ByteBuffer>, "~ByteBuffer must not throw");

static void test_empty() {
    long before = ByteBuffer::allocation_count();
    ByteBuffer b;
    check(b.size() == 0 && b.capacity() == 0 && b.empty(), "default: empty, capacity 0");
    check(b.view().empty(), "default: view() is empty");
    check(ByteBuffer::allocation_count() == before, "default: no allocation");

    ByteBuffer e{std::string_view{}};
    check(e.capacity() == 0 && ByteBuffer::allocation_count() == before,
          "from empty view: no allocation");
}

static void test_from_view() {
    long before = ByteBuffer::allocation_count();
    ByteBuffer b{"hello"};
    check(b.view() == "hello", "from view: holds the bytes");
    check(b.size() == 5 && b.capacity() == 5, "from view: capacity is exactly the size");
    check(ByteBuffer::allocation_count() == before + 1, "from view: exactly one allocation");

    std::string with_nul{"a\0b", 3};
    ByteBuffer z{with_nul};
    check(z.size() == 3 && z.view() == with_nul, "bytes, not C strings: '\\0' is kept");
}

static void test_append_growth() {
    ByteBuffer b;
    b.append("abc");
    check(b.view() == "abc" && b.capacity() == 16, "first growth: capacity 16");
    b.append("");
    check(b.view() == "abc" && b.capacity() == 16, "append of nothing changes nothing");
    b.append("defghijklmnop");  // 16 bytes: still fits
    check(b.size() == 16 && b.capacity() == 16, "exactly full: no growth");
    b.append("q");
    check(b.capacity() == 32, "growth doubles");
    check(b.view() == "abcdefghijklmnopq", "growth keeps the old bytes");

    std::string big(100, 'x');
    b.append(big);
    check(b.capacity() == 117 && b.size() == 117, "growth to exactly what's needed when doubling isn't enough");
}

static void test_append_own_bytes() {
    // The view points into b's own array. If append frees that array before copying from
    // it, this reads freed memory and ASan stops the test right here.
    ByteBuffer b{"0123456789abcdef"};  // capacity 16, full
    b.append(b.view());
    check(b.view() == "0123456789abcdef0123456789abcdef", "append(view()) while growing");

    ByteBuffer c;
    c.append("ab");                   // capacity 16, 2 used
    c.append(c.view());               // fits without growing
    check(c.view() == "abab", "append(view()) without growing");
}

static void test_consume_and_clear() {
    ByteBuffer b;
    b.append("GET a\nSET b 2\n");
    std::size_t cap = b.capacity();
    const char* start = b.view().data();
    b.consume(6);
    check(b.view() == "SET b 2\n", "consume drops bytes from the front");
    check(b.view().data() == start, "consume moves the rest to the FRONT of the same array");
    check(b.capacity() == cap, "consume keeps the capacity");
    b.consume(0);
    check(b.view() == "SET b 2\n", "consume(0) changes nothing");

    bool threw = false;
    try {
        b.consume(100);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    check(threw, "consume(n > size()) throws std::out_of_range");
    check(b.view() == "SET b 2\n", "failed consume changes nothing");

    b.consume(b.size());
    check(b.empty() && b.capacity() == cap, "consume everything: empty, capacity kept");
    b.append("x");
    b.clear();
    check(b.empty() && b.capacity() == cap, "clear: empty, capacity kept");
}

static void test_copy() {
    ByteBuffer a;
    a.append("shared?");
    long before = ByteBuffer::allocation_count();
    ByteBuffer b{a};
    check(ByteBuffer::allocation_count() == before + 1, "copy constructor allocates once");
    check(b.view() == "shared?" && b.capacity() == 7, "copy: same bytes, capacity == size");
    check(b.view().data() != a.view().data(), "copy has its own array");
    b.append("!");
    check(a.view() == "shared?", "changing the copy leaves the original alone");

    ByteBuffer empty;
    before = ByteBuffer::allocation_count();
    ByteBuffer empty_copy{empty};
    check(empty_copy.capacity() == 0 && ByteBuffer::allocation_count() == before,
          "copy of an empty buffer allocates nothing");
}

static void test_copy_assign() {
    ByteBuffer a{"first"};
    ByteBuffer b{"a much longer second value"};
    a = b;
    check(a.view() == "a much longer second value", "copy assignment copies the bytes");
    check(a.view().data() != b.view().data(), "copy assignment: separate arrays");
    b.append("!");
    check(a.view() == "a much longer second value", "copy assignment: independent");

    ByteBuffer& alias = a;  // same object, a second name (so the compiler doesn't warn)
    a = alias;
    check(a.view() == "a much longer second value", "self copy assignment keeps the bytes");

    ByteBuffer empty;
    a = empty;
    check(a.empty(), "copy-assigning an empty buffer empties it");
}

static void test_move() {
    ByteBuffer a;
    a.append("move me");
    const char* where = a.view().data();
    std::size_t cap = a.capacity();
    long before = ByteBuffer::allocation_count();

    ByteBuffer b{std::move(a)};
    check(ByteBuffer::allocation_count() == before, "move constructor allocates nothing");
    check(b.view() == "move me" && b.capacity() == cap, "move: destination has the bytes");
    check(b.view().data() == where, "move: destination took the SAME array (no copy)");
    check(a.size() == 0 && a.capacity() == 0 && a.view().empty(),
          "moved-from: empty with capacity 0 (this class's documented moved-from state)");

    a.append("reused");  // a moved-from ByteBuffer is still a working ByteBuffer
    check(a.view() == "reused", "moved-from buffer can be used again");
}

static void test_move_assign() {
    ByteBuffer a{"old contents of a"};
    ByteBuffer b{"b"};
    const char* where = b.view().data();
    long before = ByteBuffer::allocation_count();

    a = std::move(b);  // a's old array must be freed (ASan reports a leak if not)
    check(ByteBuffer::allocation_count() == before, "move assignment allocates nothing");
    check(a.view() == "b" && a.view().data() == where, "move assignment took b's array");
    check(b.empty() && b.capacity() == 0, "move assignment: b left empty");

    ByteBuffer& alias = a;
    a = std::move(alias);
    check(a.view() == "b", "self move assignment keeps the bytes");

    b = std::move(a);
    check(b.view() == "b" && a.empty(), "moving back the other way");
}

static void test_in_vector() {
    // A vector that grows moves its elements into a bigger array, but only if the move
    // constructor is noexcept. Otherwise it copies them (lesson section 9). Copies allocate;
    // moves don't. So the count shows which one the vector chose.
    std::vector<ByteBuffer> buffers;
    for (int i = 0; i < 20; ++i) {
        buffers.push_back(ByteBuffer{std::string(100, static_cast<char>('a' + i))});
    }
    long before = ByteBuffer::allocation_count();
    for (int i = 0; i < 20; ++i) {
        buffers.push_back(ByteBuffer{});  // forces several regrowths, no new arrays
    }
    check(ByteBuffer::allocation_count() == before, "vector growth moves, never copies");
    check(buffers[0].view() == std::string(100, 'a') && buffers[19].size() == 100,
          "contents survived the vector growing");
}

int main() {
    run(test_empty, "test_empty");
    run(test_from_view, "test_from_view");
    run(test_append_growth, "test_append_growth");
    run(test_append_own_bytes, "test_append_own_bytes");
    run(test_consume_and_clear, "test_consume_and_clear");
    run(test_copy, "test_copy");
    run(test_copy_assign, "test_copy_assign");
    run(test_move, "test_move");
    run(test_move_assign, "test_move_assign");
    run(test_in_vector, "test_in_vector");

    if (failures == 0) {
        std::cout << "All ByteBuffer tests passed\n";
        return 0;
    }
    std::cout << failures << " ByteBuffer test(s) failed\n";
    return 1;
}
