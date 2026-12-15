// fd.cpp: the Fd member functions. You write these (TODOs 1 to 4).
// The placeholder bodies compile but do nothing useful. Replace each one, and remove the
// [[maybe_unused]] markers as you go (they only stop "unused parameter" warnings).
//
// You'll need: ::open, ::read, ::write, ::close (from <fcntl.h> and <unistd.h>), errno,
// and std::system_error. The :: in front means "the global C function", which makes it
// obvious you're calling the POSIX function and not a member with the same name.
// Lesson section 6.7 shows how to throw a std::system_error from errno.

#include "fd.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <stdexcept>
#include <system_error>

// ---- TODO 1: constructor, destructor, get, valid, release, reset, open_count ----
// Keep open_count_ correct in every function that changes whether this object owns a
// descriptor. Hint: write reset() carefully first, then the destructor can be one line.

Fd::Fd(int fd) noexcept : fd_(fd) {
    if (fd >= 0) {
        ++open_count_;
    } else {
        fd_ = -1;
    }
}

Fd::~Fd() {
    if (fd_ >= 0) {
        ::close(fd_);
        --open_count_;
    }
}

int Fd::get() const noexcept { return valid() ? fd_ : -1; }

bool Fd::valid() const noexcept { return fd_ >= 0; }

int Fd::release() noexcept {
    if (valid()) --open_count_;
    int raw = fd_;
    fd_ = -1;
    return raw;
}

void Fd::reset(int fd) noexcept {
    if (fd == fd_) return;
    if (valid()) {
        ::close(fd_);
        --open_count_;
    }
    fd_ = fd;
    if (fd >= 0) {
        ++open_count_;
    }
}

int Fd::open_count() noexcept { return open_count_; }

// ---- TODO 2: open_read and open_write ----
// Careful: Fd can't be copied. Lesson section 5.4 explains which way of returning one
// compiles and which doesn't.

Fd Fd::open_read(const std::string& path) {
    int fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) {
        throw std::system_error(errno, std::generic_category(), path);
    }
    return Fd{fd};
}

Fd Fd::open_write(const std::string& path) {
    int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        throw std::system_error(errno, std::generic_category(), path);
    }
    return Fd{fd};
}

// ---- TODO 3: read_all ----

std::string Fd::read_all() const {
    if (fd_ < 0) {
        throw std::logic_error("read_all on an empty Fd");
    }
    std::string out;
    char chunk[4096];
    ssize_t bytes = ::read(fd_, chunk, sizeof chunk);
    while (bytes != 0) {
        if (bytes < 0) {
            if (errno == EINTR) continue;
            throw std::system_error(errno, std::generic_category(), "read");
        }
        out.append(chunk, bytes);
        bytes = ::read(fd_, chunk, sizeof chunk);
    }
    return out;
}

// ---- TODO 4: write_all ----

void Fd::write_all(std::string_view data) const {
    if (fd_ < 0) {
        throw std::logic_error("write_all on an empty Fd");
    }
    while (!data.empty()) {
        ssize_t bytes = ::write(fd_, data.data(), data.size());
        if (bytes < 0) {
            if (errno == EINTR) continue;
            throw std::system_error(errno, std::generic_category(), "write");
        }
        data.remove_prefix(static_cast<std::size_t>(bytes));
    }
}
