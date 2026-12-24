// fd.cpp: the Fd member functions.
//
// The topic 6 functions below are a finished reference version, so that this exercise
// doesn't depend on any one person's topic 6 code. If you'd rather use your own (you fixed
// it in review, after all), paste yours over them. The three NEW functions at the bottom
// are yours to write: TODOs 1 to 3.

#include "fd.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <cerrno>
#include <stdexcept>
#include <system_error>

// ---- From topic 6 (reference version) ----

Fd::Fd(int fd) noexcept : fd_(fd < 0 ? -1 : fd) {
    if (fd_ >= 0) {
        ++open_count_;
    }
}

Fd::~Fd() { reset(); }

int Fd::get() const noexcept { return fd_; }

bool Fd::valid() const noexcept { return fd_ >= 0; }

int Fd::release() noexcept {
    int fd = fd_;
    if (fd_ >= 0) {
        --open_count_;
        fd_ = -1;
    }
    return fd;
}

void Fd::reset(int fd) noexcept {
    if (fd < 0) {
        fd = -1;
    }
    if (fd == fd_) {
        return;  // reset(get()): keep it, don't close it
    }
    if (fd_ >= 0) {
        ::close(fd_);
        --open_count_;
    }
    fd_ = fd;
    if (fd_ >= 0) {
        ++open_count_;
    }
}

int Fd::open_count() noexcept { return open_count_; }

Fd Fd::open_read(const std::string& path) {
    int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        throw std::system_error(errno, std::generic_category(), path);
    }
    return Fd{fd};
}

Fd Fd::open_write(const std::string& path) {
    int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) {
        throw std::system_error(errno, std::generic_category(), path);
    }
    return Fd{fd};
}

std::string Fd::read_all() const {
    if (fd_ < 0) {
        throw std::logic_error("read_all on an empty Fd");
    }
    std::string result;
    char buf[4096];
    while (true) {
        ssize_t n = ::read(fd_, buf, sizeof buf);
        if (n > 0) {
            result.append(buf, static_cast<std::size_t>(n));
        } else if (n == 0) {
            return result;
        } else if (errno != EINTR) {
            throw std::system_error(errno, std::generic_category(), "read");
        }
    }
}

void Fd::write_all(std::string_view data) const {
    if (fd_ < 0) {
        throw std::logic_error("write_all on an empty Fd");
    }
    while (!data.empty()) {
        ssize_t n = ::write(fd_, data.data(), data.size());
        if (n >= 0) {
            data.remove_prefix(static_cast<std::size_t>(n));
        } else if (errno != EINTR) {
            throw std::system_error(errno, std::generic_category(), "write");
        }
    }
}

// ---- NEW in topic 7: yours to write ----
// The placeholder bodies compile but are wrong. Replace each one, and remove the
// [[maybe_unused]] markers as you go.

// TODO 1: move constructor. Use the member initializer list. Remember what the header says
// about open_count().
Fd::Fd(Fd&& other) noexcept : fd_(other.release()) {
    if (valid()) ++open_count_;
}

// TODO 2: move assignment. Three things to get right: the descriptor this Fd owned before,
// open_count(), and a = std::move(a). Two of the topic 6 functions above do most of the work.
Fd& Fd::operator=(Fd&& other) noexcept {
    reset(other.release());
    return *this;
}

// TODO 3: read_some. One ::read() that succeeds, retrying only on EINTR. Read straight into
// a std::string that you sized first, then shrink it to what you got.
std::string Fd::read_some(std::size_t max) const {
    if (max == 0) {
        throw std::invalid_argument("Invalid argument for max");
    }
    if (!valid()) throw std::logic_error("Empty Fd");
    std::string buf(max, '\0');
    while (true) {
        ssize_t n = ::read(fd_, buf.data(), max);
        if (n >= 0) {
            buf.resize(static_cast<std::size_t>(n));
            return buf;
        }
        if (errno != EINTR) {
            throw std::system_error(errno, std::generic_category(), "read");
        }
    }
}
