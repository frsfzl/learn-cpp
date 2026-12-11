// stats.cpp: implementations of the helpers declared in stats.h.
//
// Places you need to fill in are marked with "TODO". Read HANDOUT.md first.
// Remove each [[maybe_unused]] once the parameter is used.

#include "stats.h"

// TODO 1: sum. Use a range-for loop over xs.
int sum([[maybe_unused]] std::span<const int> xs) {
    return 0;
}

// TODO 2: min_max.
bool min_max([[maybe_unused]] std::span<const int> xs, [[maybe_unused]] int& lo,
             [[maybe_unused]] int& hi) {
    return false;
}

// TODO 3: histogram. Start from an array of all zeros (see the lesson, section 2.2).
std::array<int, kBuckets> histogram([[maybe_unused]] std::span<const int> xs,
                                    [[maybe_unused]] int lo, [[maybe_unused]] int width) {
    return {};
}

// TODO 4: remove_below. Two indexes (read and write), then resize. No erase in a loop.
std::size_t remove_below([[maybe_unused]] std::vector<int>& v, [[maybe_unused]] int threshold) {
    return 0;
}

// TODO 5: chunk.
std::vector<std::vector<int>> chunk([[maybe_unused]] std::span<const int> xs,
                                    [[maybe_unused]] std::size_t n) {
    return {};
}
