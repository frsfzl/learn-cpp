// atomic_file_test.cpp: unit tests for your AtomicFile. Provided. Do not change this file.
// Build (from this folder):
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined fd.cpp atomic_file.cpp atomic_file_test.cpp -o atomic_file_test
// It creates and deletes a few files named af_test_*.txt in the current folder.

#include <unistd.h>

#include <iostream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <type_traits>

#include "atomic_file.hpp"
#include "fd.hpp"

static int failures = 0;

static void check(bool ok, const char* what) {
    if (!ok) {
        std::cerr << "FAILED: " << what << '\n';
        ++failures;
    }
}

static bool exists(const std::string& path) {
    return ::access(path.c_str(), F_OK) == 0;
}

static std::string contents(const std::string& path) {
    return Fd::open_read(path).read_all();
}

static void put(const std::string& path, const std::string& text) {
    Fd::open_write(path).write_all(text);
}

// The handout's design requirements, checked at compile time.
static_assert(!std::is_copy_constructible_v<AtomicFile>, "AtomicFile must not be copyable");
static_assert(!std::is_copy_assignable_v<AtomicFile>, "AtomicFile must not be copy-assignable");
static_assert(!std::is_convertible_v<std::string, AtomicFile>,
              "a string must not silently become an AtomicFile");
static_assert(std::is_nothrow_destructible_v<AtomicFile>, "~AtomicFile must not throw");

static void test_commit() {
    {
        AtomicFile file{"af_test_a.txt"};
        check(file.path() == "af_test_a.txt", "path()");
        check(file.temp_path() == "af_test_a.txt.tmp", "temp_path() is path + .tmp");
        check(exists("af_test_a.txt.tmp"), "constructor created the temp file");
        check(!exists("af_test_a.txt"), "target does not exist before commit");
        file.write("one\n");
        file.write("two\n");
        file.commit();
        check(exists("af_test_a.txt"), "commit created the target");
        check(!exists("af_test_a.txt.tmp"), "commit removed the temp file name");
    }
    check(contents("af_test_a.txt") == "one\ntwo\n", "target has everything written");
    check(Fd::open_count() == 0, "no Fd left open after commit and destruction");
}

static void test_no_commit_keeps_old() {
    put("af_test_b.txt", "old contents\n");
    {
        AtomicFile file{"af_test_b.txt"};
        file.write("new contents\n");
        check(contents("af_test_b.txt") == "old contents\n", "target unchanged before commit");
        // no commit: the destructor rolls back
    }
    check(contents("af_test_b.txt") == "old contents\n", "no commit: target still has old contents");
    check(!exists("af_test_b.txt.tmp"), "no commit: temp file removed by the destructor");
    check(Fd::open_count() == 0, "no commit: Fd closed");
}

static void test_exception_rolls_back() {
    put("af_test_c.txt", "old\n");
    bool caught = false;
    try {
        AtomicFile file{"af_test_c.txt"};
        file.write("half of the new");
        throw std::runtime_error("disk on fire");
        file.commit();  // never reached
    } catch (const std::runtime_error&) {
        caught = true;
    }
    check(caught, "(setup) exception caught");
    check(contents("af_test_c.txt") == "old\n", "exception: target untouched");
    check(!exists("af_test_c.txt.tmp"), "exception: temp file removed during unwinding");
    check(Fd::open_count() == 0, "exception: Fd closed during unwinding");
}

static void test_constructor_failure() {
    bool threw = false;
    try {
        AtomicFile file{"af_test_no_such_dir/x.txt"};
    } catch (const std::system_error& e) {
        threw = true;
        check(e.code() == std::errc::no_such_file_or_directory, "missing dir: ENOENT");
        check(std::string{e.what()} == "af_test_no_such_dir/x.txt.tmp: No such file or directory",
              "missing dir: what() names the temp path");
    }
    check(threw, "constructor throws std::system_error when the temp file can't be created");
    check(Fd::open_count() == 0, "constructor failure: nothing left open");
}

static void test_misuse() {
    AtomicFile file{"af_test_d.txt"};
    file.write("x");
    file.commit();
    check(file.committed(), "committed() is true after commit");

    bool threw = false;
    try {
        file.write("y");
    } catch (const std::logic_error&) {
        threw = true;
    }
    check(threw, "write after commit throws std::logic_error");

    threw = false;
    try {
        file.commit();
    } catch (const std::logic_error&) {
        threw = true;
    }
    check(threw, "second commit throws std::logic_error");
    check(contents("af_test_d.txt") == "x", "misuse did not damage the committed file");
}

static void test_const_access() {
    const AtomicFile file{"af_test_e.txt"};
    check(!file.committed(), "committed() works on a const AtomicFile");
    check(file.path() == "af_test_e.txt", "path() works on a const AtomicFile");
}

int main() {
    test_commit();
    test_no_commit_keeps_old();
    test_exception_rolls_back();
    test_constructor_failure();
    test_misuse();
    test_const_access();
    ::unlink("af_test_a.txt");
    ::unlink("af_test_b.txt");
    ::unlink("af_test_c.txt");
    ::unlink("af_test_d.txt");
    check(!exists("af_test_e.txt.tmp") && !exists("af_test_e.txt"), "uncommitted const file cleaned up");

    if (failures == 0) {
        std::cout << "All AtomicFile tests passed\n";
        return 0;
    }
    std::cout << failures << " AtomicFile test(s) failed\n";
    return 1;
}
