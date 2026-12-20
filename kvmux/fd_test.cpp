// fd_test.cpp: unit tests for Fd. Provided. Do not change this file.
// The first half is topic 6's tests, unchanged. The rest tests TODOs 1 to 3.
// Build (from this folder):
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined fd.cpp fd_test.cpp -o fd_test
// It creates and deletes a few files named fd_test_*.txt in the current folder.

#include <fcntl.h>
#include <unistd.h>

#include <cerrno>
#include <iostream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

#include "fd.hpp"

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

// True if fd is an open descriptor in this process. fcntl fails with EBADF on a closed one.
static bool is_open(int fd) {
    return ::fcntl(fd, F_GETFD) != -1;
}

// The design rules from the header, checked at compile time.
static_assert(!std::is_copy_constructible_v<Fd>, "Fd must not be copyable");
static_assert(!std::is_copy_assignable_v<Fd>, "Fd must not be copy-assignable");
static_assert(!std::is_convertible_v<int, Fd>, "an int must not silently become an Fd");
static_assert(std::is_nothrow_destructible_v<Fd>, "~Fd must not throw");

static void test_empty() {
    Fd empty;
    check(!empty.valid(), "default Fd is not valid");
    check(empty.get() == -1, "default Fd holds -1");
    check(Fd::open_count() == 0, "default Fd is not counted");

    Fd negative{-5};
    check(negative.get() == -1, "Fd{-5} holds -1");
    check(Fd::open_count() == 0, "Fd{-5} is not counted");
}

static void test_write_then_read() {
    {
        Fd out = Fd::open_write("fd_test_a.txt");
        check(out.valid(), "open_write gives a valid Fd");
        check(Fd::open_count() == 1, "one Fd open after open_write");
        out.write_all("hello\n");
        out.write_all("");
        out.write_all("world\n");
    }
    check(Fd::open_count() == 0, "Fd closed at end of scope");

    Fd in = Fd::open_read("fd_test_a.txt");
    check(in.read_all() == "hello\nworld\n", "read_all returns what write_all wrote");
    check(in.read_all().empty(), "second read_all is empty (already at end of file)");
}

static void test_big_file() {
    std::string big;
    for (int i = 0; i < 5000; ++i) {
        big += "line " + std::to_string(i) + '\n';
    }
    {
        Fd out = Fd::open_write("fd_test_b.txt");
        out.write_all(big);
    }
    Fd in = Fd::open_read("fd_test_b.txt");
    std::string back = in.read_all();
    check(back.size() == big.size(), "big file: same size back (read_all must loop)");
    check(back == big, "big file: same bytes back");
}

static void test_open_failure() {
    bool threw = false;
    try {
        Fd in = Fd::open_read("fd_test_does_not_exist.txt");
    } catch (const std::system_error& e) {
        threw = true;
        check(e.code() == std::errc::no_such_file_or_directory, "error code is ENOENT");
        check(std::string{e.what()} == "fd_test_does_not_exist.txt: No such file or directory",
              "what() is path: reason");
    }
    check(threw, "open_read of a missing file throws std::system_error");
    check(Fd::open_count() == 0, "nothing left open after a failed open");
}

static void test_release_and_reset() {
    int raw = ::open("fd_test_a.txt", O_RDONLY);
    check(raw >= 0, "(setup) raw open worked");
    {
        Fd owner{raw};
        check(owner.get() == raw && Fd::open_count() == 1, "Fd{raw} owns raw");
        owner.reset(raw);
        check(is_open(raw) && owner.get() == raw, "reset(get()) does not close");
        int back = owner.release();
        check(back == raw && !owner.valid(), "release returns the fd and empties the Fd");
        check(Fd::open_count() == 0, "release uncounts");
    }
    check(is_open(raw), "after release, destructor did not close the fd");

    Fd a{raw};
    int other = ::open("fd_test_a.txt", O_RDONLY);
    a.reset(other);
    check(!is_open(raw), "reset(other) closed the old fd");
    check(a.get() == other && Fd::open_count() == 1, "reset(other) owns other");
    a.reset();
    check(!is_open(other) && !a.valid() && Fd::open_count() == 0, "reset() closes");
}

static void test_exception_closes() {
    int seen = -1;
    try {
        Fd in = Fd::open_read("fd_test_a.txt");
        seen = in.get();
        throw std::runtime_error("something went wrong");
    } catch (const std::runtime_error&) {
        // nothing to do: the point is what happened on the way here
    }
    check(seen >= 0 && !is_open(seen), "stack unwinding closed the fd");
    check(Fd::open_count() == 0, "open_count back to 0 after exception");
}

static void test_empty_fd_errors() {
    Fd empty;
    bool threw = false;
    try {
        empty.read_all();
    } catch (const std::logic_error&) {
        threw = true;
    }
    check(threw, "read_all on empty Fd throws std::logic_error");

    threw = false;
    try {
        empty.write_all("x");
    } catch (const std::logic_error&) {
        threw = true;
    }
    check(threw, "write_all on empty Fd throws std::logic_error");
}

static void test_read_error() {
    // Opening a directory for reading works, but read() then fails with EISDIR.
    Fd dir = Fd::open_read(".");
    bool threw = false;
    try {
        dir.read_all();
    } catch (const std::system_error& e) {
        threw = true;
        check(e.code() == std::errc::is_a_directory, "read error code is EISDIR");
        check(std::string{e.what()} == "read: Is a directory", "read error what()");
    }
    check(threw, "read_all on a directory throws std::system_error");
}

// ---- NEW in topic 7 ----

static_assert(std::is_nothrow_move_constructible_v<Fd>, "Fd must be movable, noexcept");
static_assert(std::is_nothrow_move_assignable_v<Fd>, "Fd must be move-assignable, noexcept");

static void put(const char* path, const std::string& text) {
    Fd::open_write(path).write_all(text);
}

static void test_move_construct() {  // TODO 1
    Fd a = Fd::open_read("fd_test_a.txt");
    int raw = a.get();
    Fd b{std::move(a)};
    check(b.get() == raw, "move constructor: b owns a's descriptor");
    check(a.get() == -1 && !a.valid(), "move constructor: a owns nothing now");
    check(Fd::open_count() == 1, "move constructor: open_count unchanged (nothing opened or closed)");
    check(is_open(raw), "move constructor: the descriptor is still open");
    check(b.read_all() == "hello\nworld\n", "moved-to Fd works");

    Fd empty;
    Fd also_empty{std::move(empty)};
    check(!also_empty.valid() && Fd::open_count() == 1, "moving an empty Fd gives an empty Fd");
}

static void test_move_assign() {  // TODO 2
    Fd a = Fd::open_read("fd_test_a.txt");
    Fd b = Fd::open_read("fd_test_a.txt");
    int raw_a = a.get();
    int raw_b = b.get();
    check(Fd::open_count() == 2, "(setup) two open");

    a = std::move(b);
    check(!is_open(raw_a), "move assignment closed the descriptor a used to own");
    check(a.get() == raw_b && is_open(raw_b), "move assignment: a owns b's descriptor");
    check(!b.valid(), "move assignment: b owns nothing");
    check(Fd::open_count() == 1, "move assignment: open_count went down by one");

    Fd& alias = a;  // the same object under a second name (so the compiler doesn't warn)
    a = std::move(alias);
    check(a.get() == raw_b && is_open(raw_b), "self move assignment keeps the descriptor open");
    check(Fd::open_count() == 1, "self move assignment: open_count unchanged");

    Fd empty;
    a = std::move(empty);
    check(!a.valid() && !is_open(raw_b), "assigning an empty Fd closes the old one");
    check(Fd::open_count() == 0, "assigning an empty Fd: open_count 0");
}

static void test_vector_of_fds() {  // TODOs 1 and 2 together, the way the server uses them
    std::vector<Fd> fds;
    std::vector<int> raws;
    for (int i = 0; i < 10; ++i) {
        fds.push_back(Fd::open_read("fd_test_a.txt"));  // the vector regrows several times
        raws.push_back(fds.back().get());
    }
    check(Fd::open_count() == 10, "vector: ten open after regrowing (no closes, no leaks)");
    bool all_open = true;
    for (std::size_t i = 0; i < fds.size(); ++i) {
        all_open = all_open && fds[i].get() == raws[i] && is_open(raws[i]);
    }
    check(all_open, "vector: every element still owns its own open descriptor");

    // Remove element 3 the way the server's disconnect does: shift the rest down by moving.
    for (std::size_t i = 3; i + 1 < fds.size(); ++i) {
        fds[i] = std::move(fds[i + 1]);
    }
    fds.pop_back();
    check(!is_open(raws[3]), "vector: the removed element's descriptor was closed");
    check(fds[3].get() == raws[4] && fds.back().get() == raws[9], "vector: the rest moved down");
    check(Fd::open_count() == 9, "vector: nine left");

    fds.clear();
    check(Fd::open_count() == 0, "vector: clear() closes everything");
}

static void test_read_some() {  // TODO 3
    put("fd_test_c.txt", "abcdefghij");
    Fd in = Fd::open_read("fd_test_c.txt");
    check(in.read_some(4) == "abcd", "read_some(4) reads 4 bytes");
    check(in.read_some(4) == "efgh", "read_some carries on from where it stopped");
    check(in.read_some(4) == "ij", "read_some returns fewer bytes when fewer are left");
    check(in.read_some(4).empty(), "read_some at end of file returns \"\"");
    check(in.read_some(4).empty(), "and keeps returning \"\" at end of file");

    Fd again = Fd::open_read("fd_test_c.txt");
    check(again.read_some(1000) == "abcdefghij", "read_some(big) returns what's there");

    bool threw = false;
    try {
        again.read_some(0);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    check(threw, "read_some(0) throws std::invalid_argument");

    Fd empty;
    threw = false;
    try {
        empty.read_some(10);
    } catch (const std::logic_error&) {
        threw = true;
    }
    check(threw, "read_some on an empty Fd throws std::logic_error");

    Fd dir = Fd::open_read(".");
    threw = false;
    try {
        dir.read_some(10);
    } catch (const std::system_error& e) {
        threw = std::string{e.what()} == "read: Is a directory";
    }
    check(threw, "read_some on a directory throws std::system_error \"read: Is a directory\"");
}

int main() {
    run(test_empty, "test_empty");
    run(test_write_then_read, "test_write_then_read");
    run(test_big_file, "test_big_file");
    run(test_open_failure, "test_open_failure");
    run(test_release_and_reset, "test_release_and_reset");
    run(test_exception_closes, "test_exception_closes");
    run(test_empty_fd_errors, "test_empty_fd_errors");
    run(test_read_error, "test_read_error");
    run(test_move_construct, "test_move_construct");
    run(test_move_assign, "test_move_assign");
    run(test_vector_of_fds, "test_vector_of_fds");
    run(test_read_some, "test_read_some");
    check(Fd::open_count() == 0, "everything closed at the end");
    ::unlink("fd_test_a.txt");
    ::unlink("fd_test_b.txt");
    ::unlink("fd_test_c.txt");

    if (failures == 0) {
        std::cout << "All Fd tests passed\n";
        return 0;
    }
    std::cout << failures << " Fd test(s) failed\n";
    return 1;
}
