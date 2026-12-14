// errors.hpp: the exception type for bad lines in kvsnap's input files.
// Provided. Do not change this file.
#pragma once

#include <stdexcept>
#include <string>

// Thrown when a file kvsnap reads (the config or the snapshot) contains something wrong.
// what() reads "FILE:LINE: message", or "FILE: message" when line is 0 (a problem with the
// file as a whole, like a missing setting).
//
// The ": public std::runtime_error" part makes a ParseError a kind of std::runtime_error,
// so a catch (const std::exception&) also catches it. Lesson section 7.3 shows the pattern;
// topic 7 explains inheritance properly.
class ParseError : public std::runtime_error {
public:
    ParseError(const std::string& file, int line, const std::string& message)
        : std::runtime_error(format(file, line, message)), line_(line) {}

    int line() const noexcept { return line_; }

private:
    static std::string format(const std::string& file, int line, const std::string& message) {
        if (line == 0) {
            return file + ": " + message;
        }
        return file + ":" + std::to_string(line) + ": " + message;
    }

    int line_;
};
