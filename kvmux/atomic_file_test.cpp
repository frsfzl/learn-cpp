// atomic_file_test.cpp: unit tests for AtomicFile. Provided. Do not change this file.
// The first half is topic 6's tests, unchanged. The second half (from "NEW in topic 7")
// tests moving, TODO 5.
// Build (from this folder):
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined fd.cpp atomic_file.cpp atomic_file_test.cpp -o atomic_file_test
// It creates and deletes a few files named af_test_*.txt in the current folder.

#include <unistd.h>

#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

#include "atomic_file.hpp"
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

// ---- NEW in topic 7: moving (TODO 5) ----

static_assert(std::is_nothrow_move_constructible_v<AtomicFile>,
              "AtomicFile must be movable, and the move must be noexcept");
static_assert(std::is_nothrow_move_assignable_v<AtomicFile>,
              "AtomicFile must be move-assignable, and that must be noexcept");

static void test_move_construct() {
    std::optional<AtomicFile> a;  // an optional, so the test can destroy a whenever it likes
    a.emplace("af_test_m1.txt");
    a->write("written through a, ");

    AtomicFile b{std::move(*a)};
    check(b.path() == "af_test_m1.txt", "move: b has the path");
    check(b.temp_path() == "af_test_m1.txt.tmp", "move: b has the temp path");
    check(!a->committed() && !b.committed(), "move: neither is committed");
    check(Fd::open_count() == 1, "move: still exactly one Fd open");

    bool threw = false;
    try {
        a->write("x");
    } catch (const std::logic_error&) {
        threw = true;
    }
    check(threw, "moved-from: write throws std::logic_error");

    threw = false;
    try {
        a->commit();
    } catch (const std::logic_error&) {
        threw = true;
    } catch (const std::exception& e) {
        std::cerr << "  (moved-from commit threw something else: " << e.what() << ")\n";
    }
    check(threw, "moved-from: commit throws std::logic_error (not system_error, not nothing)");

    a.reset();  // runs the moved-from object's destructor
    check(exists("af_test_m1.txt.tmp"), "moved-from destructor must NOT delete b's temp file");

    b.write("finished through b\n");
    b.commit();
    check(contents("af_test_m1.txt") == "written through a, finished through b\n",
          "the moved-to object carries on where the old one stopped");
    check(Fd::open_count() == 0, "move: no Fd left open after commit");
}

static void test_move_assign() {
    AtomicFile a{"af_test_m2.txt"};
    a.write("a's draft\n");
    AtomicFile b{"af_test_m3.txt"};
    b.write("b's draft\n");
    check(Fd::open_count() == 2, "(setup) two temp files open");

    a = std::move(b);  // a's own draft is abandoned: its temp file must be closed and deleted
    check(!exists("af_test_m2.txt.tmp"), "move assignment deletes the target's old temp file");
    check(Fd::open_count() == 1, "move assignment closes the target's old Fd");
    check(a.path() == "af_test_m3.txt", "move assignment: a now writes af_test_m3.txt");

    a.commit();
    check(contents("af_test_m3.txt") == "b's draft\n", "commit through a writes b's draft");
    check(!exists("af_test_m2.txt"), "a's abandoned draft never became a file");

    AtomicFile c{"af_test_m4.txt"};
    c.write("kept\n");
    AtomicFile& alias = c;  // the same object under a second name
    c = std::move(alias);
    c.commit();
    check(contents("af_test_m4.txt") == "kept\n", "self move assignment changes nothing");
}

// Returning a NAMED local needs a move constructor (lesson section 12). In topic 6 this
// function would not have compiled.
static AtomicFile make_draft(const std::string& path, std::string_view text) {
    AtomicFile file{path};
    file.write(text);
    return file;
}

static void test_return_and_vector() {
    {
        AtomicFile d = make_draft("af_test_m5.txt", "from a function\n");
        d.commit();
    }
    check(contents("af_test_m5.txt") == "from a function\n", "returned AtomicFile commits");

    {
        std::vector<AtomicFile> drafts;
        drafts.push_back(make_draft("af_test_v0.txt", "zero\n"));
        drafts.push_back(make_draft("af_test_v1.txt", "one\n"));
        drafts.push_back(make_draft("af_test_v2.txt", "two\n"));  // the vector regrows here
        check(Fd::open_count() == 3, "vector: three temp files open");
        drafts[0].commit();
        drafts[2].commit();
        // drafts[1] is never committed: the vector's destructor destroys it, which must
        // delete its temp file.
    }
    check(contents("af_test_v0.txt") == "zero\n" && contents("af_test_v2.txt") == "two\n",
          "vector: committed drafts are on disk");
    check(!exists("af_test_v1.txt") && !exists("af_test_v1.txt.tmp"),
          "vector: the uncommitted draft left nothing behind");
    check(Fd::open_count() == 0, "vector: nothing left open");
}

int main() {
    run(test_commit, "test_commit");
    run(test_no_commit_keeps_old, "test_no_commit_keeps_old");
    run(test_exception_rolls_back, "test_exception_rolls_back");
    run(test_constructor_failure, "test_constructor_failure");
    run(test_misuse, "test_misuse");
    run(test_const_access, "test_const_access");
    run(test_move_construct, "test_move_construct");
    run(test_move_assign, "test_move_assign");
    run(test_return_and_vector, "test_return_and_vector");
    ::unlink("af_test_a.txt");
    ::unlink("af_test_b.txt");
    ::unlink("af_test_c.txt");
    ::unlink("af_test_d.txt");
    for (const char* name : {"af_test_m1.txt", "af_test_m3.txt", "af_test_m4.txt", "af_test_m5.txt",
                             "af_test_v0.txt", "af_test_v2.txt"}) {
        ::unlink(name);
    }
    check(!exists("af_test_e.txt.tmp") && !exists("af_test_e.txt"), "uncommitted const file cleaned up");

    if (failures == 0) {
        std::cout << "All AtomicFile tests passed\n";
        return 0;
    }
    std::cout << failures << " AtomicFile test(s) failed\n";
    return 1;
}
