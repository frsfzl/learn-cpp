// fd.hpp: an RAII owner for one POSIX file descriptor.
// Provided. Do not change this file. You write fd.cpp (TODOs 1 to 4).
//
// This is the class your server will wrap every socket in. socket() and accept() return
// plain ints, exactly like open(). Wrap them in an Fd the moment you get them, and the
// descriptor is closed on every path out of the function: return, break, or exception.
#pragma once

#include <string>
#include <string_view>

class Fd {
public:
    // An Fd that owns nothing. get() returns -1, valid() returns false.
    Fd() noexcept = default;

    // Takes ownership of fd: from now on this object is responsible for closing it.
    // Passing -1 (or any negative number) gives an Fd that owns nothing.
    explicit Fd(int fd) noexcept;

    // Closes the descriptor if this object owns one. Errors from close() are ignored,
    // because a destructor must not throw.
    ~Fd();

    // Two Fd objects must never own the same descriptor (it would be closed twice).
    // Lesson section 4 covers why these are deleted and what the alternatives are.
    Fd(const Fd&) = delete;
    Fd& operator=(const Fd&) = delete;

    // Open a file and return an Fd that owns it. On failure, throw std::system_error built
    // from errno, with the path as the message, so what() looks like
    //   "notes.txt: No such file or directory"
    // open_read uses O_RDONLY. open_write uses O_WRONLY | O_CREAT | O_TRUNC with mode 0644.
    static Fd open_read(const std::string& path);
    static Fd open_write(const std::string& path);

    int get() const noexcept;     // the descriptor, or -1
    bool valid() const noexcept;  // get() >= 0

    // Gives up ownership without closing: returns the descriptor and leaves this object
    // owning nothing. The caller is now responsible for closing it.
    int release() noexcept;

    // Closes the current descriptor (if any) and takes ownership of fd instead.
    // reset() with no argument just closes. reset(get()) must not close the descriptor.
    void reset(int fd = -1) noexcept;

    // Reads from the current position until end of file and returns everything read.
    // read() may return fewer bytes than asked for; keep calling it until it returns 0.
    // If read() fails with EINTR, try again. Any other failure: throw std::system_error
    // from errno, with the message "read".
    // Calling it on an Fd that owns nothing throws std::logic_error.
    std::string read_all() const;

    // Writes every byte of data. write() may write fewer bytes than asked for; keep
    // calling it with the rest. EINTR: try again. Other failures: throw std::system_error
    // from errno, with the message "write".
    // Calling it on an Fd that owns nothing throws std::logic_error.
    void write_all(std::string_view data) const;

    // How many Fd objects currently own a descriptor. The tests use it to prove that
    // every descriptor gets closed, including when an exception is thrown.
    static int open_count() noexcept;

private:
    int fd_ = -1;
    inline static int open_count_ = 0;
};
