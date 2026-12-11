// stats_test.cpp: unit tests for stats.cpp. Provided. Do not change this file.
// Build:
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined stats.cpp stats_test.cpp -o stats_test

#include <array>
#include <iostream>
#include <vector>

#include "stats.h"

static int failures = 0;

// Prints a message for a failed check. The line number tells you which check it was.
static void check(bool ok, int line, const char* what) {
    if (!ok) {
        std::cout << "FAIL (stats_test.cpp line " << line << "): " << what << '\n';
        ++failures;
    }
}
#define CHECK(expr) check((expr), __LINE__, #expr)

static void test_sum() {
    std::vector<int> v{3, -1, 10};
    CHECK(sum(v) == 12);

    std::vector<int> empty;
    CHECK(sum(empty) == 0);

    // The same function works on a std::array and on a plain C array, through std::span.
    std::array<int, 4> a{1, 2, 3, 4};
    CHECK(sum(a) == 10);
    int c_array[3] = {5, 5, 5};
    CHECK(sum(c_array) == 15);

    // A span can look at part of a vector: here, only the middle three values.
    std::vector<int> w{100, 1, 2, 3, 100};
    CHECK(sum(std::span<const int>{w}.subspan(1, 3)) == 6);
}

static void test_min_max() {
    std::vector<int> v{4, -7, 12, 0, 12};
    int lo = 99;
    int hi = 99;
    CHECK(min_max(v, lo, hi));
    CHECK(lo == -7);
    CHECK(hi == 12);

    std::vector<int> one{42};
    CHECK(min_max(one, lo, hi));
    CHECK(lo == 42 && hi == 42);

    // Empty: returns false and must not touch lo and hi.
    std::vector<int> empty;
    lo = 1;
    hi = 2;
    CHECK(!min_max(empty, lo, hi));
    CHECK(lo == 1 && hi == 2);

    // All negative: lo and hi must not be stuck at some starting value like 0.
    std::vector<int> neg{-5, -2, -9};
    CHECK(min_max(neg, lo, hi));
    CHECK(lo == -9 && hi == -2);
}

static void test_histogram() {
    std::vector<int> v{1, 5, 12, 49, 50, -3};
    std::array<int, kBuckets> expected{2, 1, 0, 0, 1};
    CHECK(histogram(v, 0, 10) == expected);

    // Buckets of width 1 starting at -2: [-2,-1) [-1,0) [0,1) [1,2) [2,3)
    std::vector<int> w{-2, -2, -1, 0, 2, 3, -3};
    std::array<int, kBuckets> expected_w{2, 1, 1, 0, 1};
    CHECK(histogram(w, -2, 1) == expected_w);

    // Nothing counted: every bucket must be 0, not garbage.
    std::vector<int> empty;
    std::array<int, kBuckets> zeros{};
    CHECK(histogram(empty, 0, 10) == zeros);
}

static void test_remove_below() {
    std::vector<int> v{5, 1, 7, 2, 9};
    std::size_t cap = v.capacity();
    const int* buffer = v.data();
    CHECK(remove_below(v, 5) == 2);
    CHECK((v == std::vector<int>{5, 7, 9}));
    CHECK(v.capacity() == cap);   // no reallocation
    CHECK(v.data() == buffer);    // still the same heap buffer

    std::vector<int> all_go{1, 2, 3};
    CHECK(remove_below(all_go, 100) == 3);
    CHECK(all_go.empty());

    std::vector<int> all_stay{10, 20};
    CHECK(remove_below(all_stay, -5) == 0);
    CHECK((all_stay == std::vector<int>{10, 20}));

    std::vector<int> empty;
    CHECK(remove_below(empty, 0) == 0);
    CHECK(empty.empty());

    // Values equal to the threshold stay.
    std::vector<int> edges{3, 2, 3, 4, 1, 3};
    CHECK(remove_below(edges, 3) == 2);
    CHECK((edges == std::vector<int>{3, 3, 4, 3}));
}

static void test_chunk() {
    std::vector<int> v{1, 2, 3, 4, 5};
    auto rows = chunk(v, 2);
    CHECK(rows.size() == 3);
    CHECK((rows == std::vector<std::vector<int>>{{1, 2}, {3, 4}, {5}}));

    // n larger than the input: one short row.
    CHECK((chunk(v, 10) == std::vector<std::vector<int>>{{1, 2, 3, 4, 5}}));

    // n == 1: one row per value.
    CHECK(chunk(v, 1).size() == 5);

    // Exact fit: no empty row at the end.
    std::vector<int> six{1, 2, 3, 4, 5, 6};
    CHECK((chunk(six, 3) == std::vector<std::vector<int>>{{1, 2, 3}, {4, 5, 6}}));

    std::vector<int> empty;
    CHECK(chunk(empty, 3).empty());
}

int main() {
    test_sum();
    test_min_max();
    test_histogram();
    test_remove_below();
    test_chunk();

    if (failures == 0) {
        std::cout << "All stats tests passed\n";
        return 0;
    }
    std::cout << failures << " check(s) failed\n";
    return 1;
}
