// line_buffer.hpp: splits a stream of bytes into lines. Provided. Do not change this file,
// except for TODO 6.
//
// This is topic 5's LineBuffer, rebuilt on top of your ByteBuffer. In topic 5 it managed its
// own new[]/delete[] and could not be copied or moved. Now ByteBuffer owns the memory, and
// LineBuffer just USES a ByteBuffer, so it shouldn't need to write any special member
// functions at all (lesson section 10: the rule of zero).
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "byte_buffer.hpp"

class LineBuffer {
public:
    LineBuffer() = default;

    // Nothing to free here: buf_'s own destructor frees the memory. Declared anyway, to make
    // it obvious that cleanup was thought about.
    ~LineBuffer() = default;

    // A client that sends more than this many bytes without a '\n' is cut off. Without a
    // limit, one client could make the server buffer gigabytes.
    static constexpr std::size_t kMaxLine = 1024;

    // Adds bytes that arrived from the client.
    void feed(std::string_view bytes);

    // If a complete line is buffered: removes it (and its '\n') from the buffer and returns
    // it without the '\n', and without one '\r' just before the '\n'. Otherwise nullopt.
    std::optional<std::string> next_line();

    // Bytes buffered but not yet returned as a line.
    std::size_t pending() const noexcept;

    // True if more than kMaxLine bytes are buffered with no '\n' among them.
    bool overlong() const noexcept;

private:
    ByteBuffer buf_;
};
