// byte_buffer.hpp: TODO 4. You design and write this class from scratch.
//
// ByteBuffer owns a growable array of bytes on the heap, which it manages ITSELF with
// new[] and delete[] (no std::string or std::vector inside; that's the whole point). It's the
// one class in this exercise that needs all five special member functions.
//
// The handout (Part B) says what it must do, and byte_buffer_test.cpp shows every way it
// gets used. Every other decision is yours: the members, which functions are const,
// noexcept, explicit or inline, and how you write the copy and move functions.
#pragma once

#include <string_view>

class ByteBuffer {
   public:
    ByteBuffer() noexcept = default;
    explicit ByteBuffer(std::string_view bytes);

    ~ByteBuffer();

    ByteBuffer(const ByteBuffer& other);
    ByteBuffer& operator=(const ByteBuffer& other);

    ByteBuffer(ByteBuffer&& other) noexcept;
    ByteBuffer& operator=(ByteBuffer&& other) noexcept;

    void append(std::string_view bytes);
    void consume(std::size_t n);
    void clear() noexcept;

    std::string_view view() const noexcept;
    std::size_t size() const noexcept;
    std::size_t capacity() const noexcept;
    bool empty() const noexcept;

    static long allocation_count() noexcept;

   private:
    char* bytes_ = nullptr;
    std::size_t size_ = 0;
    std::size_t capacity_ = 0;
    inline static long allocations_ = 0;
};
