// line_buffer.h: a growable byte buffer that splits incoming bytes into lines.
// Provided. Do not change this file, except for TODO 13 (the explicit decision).
//
// This is the receive buffer your server will use. TCP delivers a stream of bytes, not
// lines: one recv() call might return half a command, or three and a half commands.
// The server appends whatever arrived, then takes out every complete line.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

class LineBuffer {
   public:
    static constexpr std::size_t kDefaultCapacity = 16;

    // Allocates room for initial_capacity bytes on the heap with new[].
    // A request for 0 gives a capacity of 1. The buffer starts empty.
    // TODO 13: should this constructor be explicit? Decide, then add or leave out the keyword.
    // Yes, this constructor should be explicit because there is real work happening every time you
    // create an object of this class, so it should be very intentional when you create it, and copy
    // initialization should not be allowed.
    explicit LineBuffer(std::size_t initial_capacity);

    // Same as LineBuffer(kDefaultCapacity). Write it as a delegating constructor.
    LineBuffer();

    // Frees the heap memory.
    ~LineBuffer();

    // Copying is switched off. Lesson section 9 explains why; topic 6 explains how to do it right.
    LineBuffer(const LineBuffer&) = delete;
    LineBuffer& operator=(const LineBuffer&) = delete;

    // Adds bytes to the end of the buffer. If they don't fit, the capacity doubles
    // (repeatedly, if needed) until they do: new array, copy the old bytes, free the old array.
    // Example: capacity 4 holding 3 bytes, append 10 bytes: 13 > 4, 8, so capacity becomes 16.
    void append(std::string_view bytes);

    // If the buffer holds a complete line (some bytes followed by '\n'):
    //   stores the line in out WITHOUT the '\n', and also without one '\r' just before it,
    //   removes the line and its '\n' from the front of the buffer, and returns true.
    // Otherwise returns false and leaves out and the buffer unchanged.
    // The capacity never shrinks.
    bool next_line(std::string& out);

    std::size_t size() const;      // bytes currently held (not yet taken out as lines)
    std::size_t capacity() const;  // bytes the current array can hold
    bool empty() const;            // size() == 0

    // A view of the bytes currently held. It points into this buffer's array, so it is
    // invalid after the next append or next_line.
    std::string_view pending() const;

    // How many LineBuffer objects exist right now. Constructors add one, the destructor
    // subtracts one. The tests use it to check that destructors run.
    static int live_count();

   private:
    char* data_;            // heap array of capacity_ bytes, from new[]
    std::size_t size_;      // bytes in use, at data_[0] .. data_[size_ - 1]
    std::size_t capacity_;  // length of the array

    inline static int live_ = 0;  // shared by all LineBuffers (lesson section 10)
};
