// noise.cpp: what's left in heap memory after delete[]?
// Build WITHOUT sanitizers, and without optimization (-O2 may delete the "pointless" writes):
//   g++ -std=c++20 -Wall -Wextra -g -O0 noise.cpp -o noise && ./noise
// Then open before.pgm and after.pgm side by side.

#include <cstddef>
#include <fstream>
#include <iostream>
#include <string>

constexpr int kWidth = 64;  // bytes per row; a multiple of 8, so 8-byte pointers line up
constexpr int kHeight = 64;
constexpr int kScale = 8;  // each byte becomes an 8x8 block of pixels, so no zooming needed
constexpr std::size_t kSize = kWidth * kHeight;

// Writes width * height bytes as a grayscale image, each byte drawn as a scale x scale square.
void write_pgm(const std::string& path, const unsigned char* data, int width, int height,
               int scale) {
    std::ofstream out{path, std::ios::binary};
    out << "P5\n" << width * scale << ' ' << height * scale << "\n255\n";
    for (int y = 0; y < height * scale; ++y) {
        for (int x = 0; x < width * scale; ++x) {
            out.put(static_cast<char>(data[(y / scale) * width + (x / scale)]));
        }
    }
}

// A checkerboard of 8x8-byte squares, black (0) and white (255): easy to recognize in noise.
void fill_checkerboard(unsigned char* data) {
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            bool white = ((x / 8) + (y / 8)) % 2 == 0;
            data[y * kWidth + x] = white ? 255 : 0;
        }
    }
}

// Prints how many bytes of after differ from before, and where the first and last ones are.
void report_changes(const unsigned char* before, const unsigned char* after) {
    std::size_t changed = 0;
    std::size_t first = kSize;
    std::size_t last = 0;
    for (std::size_t i = 0; i < kSize; ++i) {
        if (before[i] != after[i]) {
            ++changed;
            if (first == kSize) {
                first = i;
            }
            last = i;
        }
    }
    std::cout << changed << " of " << kSize << " bytes changed";
    if (changed > 0) {
        std::cout << " (bytes " << first << " to " << last << ")";
    }
    std::cout << '\n';
}

int main() {
    // 1. Fill an array with the pattern, keep a copy to compare against, and free it.
    unsigned char* old_data = new unsigned char[kSize];
    fill_checkerboard(old_data);
    unsigned char* reference = new unsigned char[kSize];  // allocated BEFORE the delete,
    fill_checkerboard(reference);                         // so it can't reuse old_data's memory
    write_pgm("before.pgm", old_data, kWidth, kHeight, kScale);
    std::cout << "old array at " << static_cast<void*>(old_data) << '\n';
    delete[] old_data;

    // 2. Ask for the same amount again, WITHOUT {}: nothing initializes these bytes.
    unsigned char* view = new unsigned char[kSize];
    std::cout << "new array at " << static_cast<void*>(view)
              << (static_cast<void*>(view) == static_cast<void*>(old_data)
                      ? "  (same address!)\n"
                      : "  (different address)\n");

    // 3. Save what's in it, and compare with the pattern.
    write_pgm("after.pgm", view, kWidth, kHeight, kScale);
    report_changes(reference, view);

    delete[] view;
    delete[] reference;
}
