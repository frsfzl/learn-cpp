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
