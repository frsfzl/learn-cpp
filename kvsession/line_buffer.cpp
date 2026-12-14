// line_buffer.cpp: the receive buffer (Part A, TODOs 1 to 5).
// The spec for every function is the comment above it in line_buffer.h.
// Build and test:
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined line_buffer.cpp
//   line_buffer_test.cpp -o line_buffer_test

#include "line_buffer.hpp"

#include <endian.h>

#include <cstring>
#include <iterator>
#include <memory>
#include <string_view>

// TODO 1: the two constructors.
//   - LineBuffer(std::size_t): use a member initializer list for all three members
//     (lesson section 5.3). Then allocate the array with new[] (lesson section 8) and
//     count this object in live_.
//   - LineBuffer(): a delegating constructor (lesson section 5.6). Its body stays empty.
LineBuffer::LineBuffer(std::size_t initial_capacity)
    : data_(nullptr), size_(0), capacity_(initial_capacity) {
    if (capacity_ == 0) {
        capacity_ = 1;
    }
    data_ = new char[capacity_];
    ++live_;
}

LineBuffer::LineBuffer() : LineBuffer(kDefaultCapacity) {}

// TODO 2: the destructor. Free the array (which form of delete?) and uncount this object.
LineBuffer::~LineBuffer() {
    delete[] data_;
    --live_;
}

// TODO 3: the small accessors. One line each.
std::size_t LineBuffer::size() const { return size_; }
std::size_t LineBuffer::capacity() const { return capacity_; }
bool LineBuffer::empty() const { return size_ == 0; }
std::string_view LineBuffer::pending() const { return std::string_view(data_, size_); }
int LineBuffer::live_count() { return live_; }

// TODO 4: append. If the bytes don't fit, grow first: pick the new capacity by doubling,
//         allocate the new array, copy the old bytes over, free the old array, update the
//         members. Then copy the new bytes in after the old ones. std::memcpy is fine here
//         (it's the same function as in C).
void LineBuffer::append(std::string_view bytes) {
    std::size_t needed = size_ + bytes.size();
    if (needed > capacity_) {
        std::size_t bigger = capacity_;
        while (needed > bigger) {
            bigger *= 2;
        }

        char* fresh = new char[bigger];
        for (std::size_t i = 0; i < size_; ++i) {
            fresh[i] = data_[i];
        }
        delete[] data_;
        data_ = fresh;
        capacity_ = bigger;
    }
    std::memcpy(&data_[size_], bytes.data(), bytes.size());
    size_ = needed;
}

// TODO 5: next_line. Find the first '\n' among the bytes in use (a loop, or std::memchr).
//         Build the line in out (out.assign(pointer, length) copies length chars).
//         Then move the bytes after the '\n' to the front of the array. The source and
//         destination can overlap, so std::memcpy is NOT allowed here. Which C function is?
bool LineBuffer::next_line(std::string& out) {
    const char* ps = static_cast<const char*>(std::memchr(data_, '\n', size_));
    if (ps == nullptr) {
        return false;
    }
    bool isCarriageReturn = ps != data_ && *(ps - 1) == '\r';
    std::size_t length = isCarriageReturn ? ps - data_ - 1 : ps - data_;
    out.assign(data_, length);

    size_ -= ps - data_ + 1;
    std::memmove(data_, ps + 1, size_);

    return true;
}
