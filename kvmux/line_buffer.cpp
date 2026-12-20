// line_buffer.cpp: provided, but next_line has two planted bugs (TODO 7).
// One is a warning from g++. The other is silent: no warning, no sanitizer error, just the
// wrong line, and only sometimes. line_buffer_test.cpp catches it.
#include "line_buffer.hpp"

#include <utility>

void LineBuffer::feed(std::string_view bytes) { buf_.append(bytes); }

std::optional<std::string> LineBuffer::next_line() {
    std::string_view data = buf_.view();
    std::size_t newline = data.find('\n');
    if (newline == std::string_view::npos) {
        return std::nullopt;
    }
    std::string_view line = data.substr(0, newline);
    buf_.consume(newline + 1);  // the line has been taken, so drop it from the buffer
    if (!line.empty() && line.back() == '\r') {
        line.remove_suffix(1);
    }
    std::string result{line};
    return std::move(result);  // move the string out instead of copying it
}

std::size_t LineBuffer::pending() const noexcept { return buf_.size(); }

bool LineBuffer::overlong() const noexcept {
    return buf_.size() > kMaxLine && buf_.view().find('\n') == std::string_view::npos;
}
