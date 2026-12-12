// stats.cpp: implementations of the helpers declared in stats.h.
//
// Places you need to fill in are marked with "TODO". Read HANDOUT.md first.
// Remove each [[maybe_unused]] once the parameter is used.

#include "stats.h"

#include <algorithm>

// TODO 1: sum. Use a range-for loop over xs.
int sum(std::span<const int> xs) {
    int total = 0;
    for (int x : xs) {
        total += x;
    }
    return total;
}

// TODO 2: min_max.
bool min_max(std::span<const int> xs, int& lo, int& hi) {
    if (xs.empty()) {
        return false;
    }

    int min = xs[0];
    int max = xs[0];
    for (int x : xs) {
        if (x < min) min = x;
        if (x > max) max = x;
    }

    lo = min;
    hi = max;

    return true;
}

// TODO 3: histogram. Start from an array of all zeros (see the lesson, section 2.2).
std::array<int, kBuckets> histogram(std::span<const int> xs, int lo, int width) {
    std::array<int, kBuckets> counts{};
    for (int x : xs) {
        if (x < lo) {
            continue;
        }
        std::size_t index = (x - lo) / width;
        if (index < kBuckets) {
            counts[index] += 1;
        }
    }

    return counts;
}

// TODO 4: remove_below. Two indexes (read and write), then resize. No erase in a loop.
std::size_t remove_below(std::vector<int>& v, int threshold) {
    std::size_t removed = 0;
    std::size_t w = 0;
    for (std::size_t r = 0; r < v.size(); ++r) {
        if (v[r] >= threshold) {
            v[w] = v[r];
            ++w;
        } else {
            ++removed;
        }
    }
    v.resize(w);
    return removed;
}

// TODO 5: chunk.
std::vector<std::vector<int>> chunk(std::span<const int> xs, std::size_t n) {
    std::vector<std::vector<int>> chunks;
    if (xs.empty()) {
        return chunks;
    }
    std::size_t remaining = xs.size();
    for (std::size_t i = 0; i < xs.size(); i += n) {
        std::span<const int> subspan = xs.subspan(i, std::min(n, remaining));
        std::vector<int> copy(subspan.begin(), subspan.end());
        chunks.push_back(copy);
        remaining -= n;
    }
    return chunks;
}
