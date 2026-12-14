// fd_test.cpp: unit tests for Fd. Provided. Do not change this file.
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

#include "fd.hpp"

static int failures = 0;

static void check(bool ok, const char* what) {
    if (!ok) {
        std::cerr << "FAILED: " << what << '\n';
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

int main() {
    test_empty();
    test_write_then_read();
    test_big_file();
    test_open_failure();
    test_release_and_reset();
    test_exception_closes();
    test_empty_fd_errors();
    test_read_error();
    ::unlink("fd_test_a.txt");
    ::unlink("fd_test_b.txt");

    if (failures == 0) {
        std::cout << "All Fd tests passed\n";
        return 0;
    }
    std::cout << failures << " Fd test(s) failed\n";
    return 1;
}
