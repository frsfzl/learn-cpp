// fd.hpp: an RAII owner for one POSIX file descriptor, now movable.
// Provided. Do not change this file. You write the three new functions in fd.cpp
// (TODOs 1 to 3). Everything else is your topic 6 class.
//
// In topic 6 an Fd could not be copied OR moved, so it could only live in one place for its
// whole life: you could not put it in a std::vector, or return a named one from a function.
// Your server needs exactly that: one Fd per connected client, held in a std::vector that
// grows when a client connects and shrinks when one leaves. Moving is how ownership of the
// descriptor travels from one Fd object to another without ever being shared.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

class Fd {
public:
    // An Fd that owns nothing. get() returns -1, valid() returns false.
    Fd() noexcept = default;

    // Takes ownership of fd. A negative fd gives an Fd that owns nothing.
    explicit Fd(int fd) noexcept;

    // Closes the descriptor if this object owns one.
    ~Fd();

    // Copying stays forbidden: two Fd objects must never own the same descriptor.
    Fd(const Fd&) = delete;
    Fd& operator=(const Fd&) = delete;

    // NEW, TODO 1. Move constructor: the new Fd takes over other's descriptor, and other is
    // left owning nothing (other.get() == -1). Nothing is opened or closed, so open_count()
    // does not change.
    Fd(Fd&& other) noexcept;

    // NEW, TODO 2. Move assignment: this Fd closes the descriptor it owns (if any), then
    // takes over other's, and other is left owning nothing. Moving an Fd into itself
    // (a = std::move(a)) must leave it owning the same descriptor, still open.
    Fd& operator=(Fd&& other) noexcept;

    // Open a file and return an Fd that owns it. Throws std::system_error ("PATH: reason").
    static Fd open_read(const std::string& path);
    static Fd open_write(const std::string& path);

    int get() const noexcept;
    bool valid() const noexcept;
    int release() noexcept;
    void reset(int fd = -1) noexcept;

    // Reads until end of file. Throws std::system_error ("read") or std::logic_error (empty Fd).
    std::string read_all() const;

    // NEW, TODO 3. ONE successful ::read() of at most max bytes. Returns what it read, which
    // may be fewer than max bytes. An empty string means end of file. EINTR: try again.
    // Other failures throw std::system_error from errno with the message "read".
    // Throws std::logic_error on an empty Fd, and std::invalid_argument if max is 0
    // (a read of 0 bytes would return "" and look like end of file).
    //
    // This is the call your server makes when poll() says a client has sent something:
    // read whatever has arrived, no more, and never wait for the rest.
    std::string read_some(std::size_t max) const;

    // Writes every byte. Throws std::system_error ("write") or std::logic_error (empty Fd).
    void write_all(std::string_view data) const;

    // How many Fd objects currently own a descriptor.
    static int open_count() noexcept;

private:
    int fd_ = -1;
    inline static int open_count_ = 0;
};
