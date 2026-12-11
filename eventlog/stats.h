// stats.h: small helpers for working with sequences of readings.
// Provided. Do not change this file. You implement these in stats.cpp.
#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <vector>

// Number of buckets that histogram() fills.
constexpr std::size_t kBuckets = 5;

// Returns the sum of all values in xs. Returns 0 when xs is empty.
// You may assume the sum fits in an int.
int sum(std::span<const int> xs);

// If xs is empty, returns false and leaves lo and hi unchanged.
// Otherwise stores the smallest value in lo, the largest value in hi, and returns true.
bool min_max(std::span<const int> xs, int& lo, int& hi);

// Counts values into kBuckets buckets of equal width. Bucket 0 starts at lo.
// Bucket i counts the values v with  lo + i*width <= v < lo + (i+1)*width.
// Values below bucket 0 or above the last bucket are not counted anywhere.
// Requires width >= 1. You may assume none of the arithmetic overflows.
// Example: for xs = {1, 5, 12, 49, 50, -3}, lo = 0, width = 10, the result is
//   {2, 1, 0, 0, 1}: 1 and 5 are in [0,10), 12 is in [10,20), 49 is in [40,50),
//   and 50 and -3 are outside every bucket.
std::array<int, kBuckets> histogram(std::span<const int> xs, int lo, int width);

// Removes every value less than threshold from v. The values that stay keep their order.
// Returns how many values were removed.
// Works in place: no second vector, and v must not reallocate (capacity stays the same).
// Example: v = {5, 1, 7, 2, 9}, threshold = 5: v becomes {5, 7, 9} and it returns 2.
std::size_t remove_below(std::vector<int>& v, int threshold);

// Splits xs into rows of n values each, keeping the order. The last row may be shorter.
// Requires n >= 1. An empty xs gives an empty result (zero rows).
// Example: for xs = {1, 2, 3, 4, 5} and n = 2, the result is {{1, 2}, {3, 4}, {5}}.
std::vector<std::vector<int>> chunk(std::span<const int> xs, std::size_t n);
