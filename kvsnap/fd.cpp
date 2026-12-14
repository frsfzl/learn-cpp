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
#include <stdexcept>
#include <system_error>

// ---- TODO 1: constructor, destructor, get, valid, release, reset, open_count ----
// Keep open_count_ correct in every function that changes whether this object owns a
// descriptor. Hint: write reset() carefully first, then the destructor can be one line.

Fd::Fd([[maybe_unused]] int fd) noexcept {}

Fd::~Fd() {}

int Fd::get() const noexcept { return -1; }

bool Fd::valid() const noexcept { return false; }

int Fd::release() noexcept { return -1; }

void Fd::reset([[maybe_unused]] int fd) noexcept {}

int Fd::open_count() noexcept { return open_count_; }

// ---- TODO 2: open_read and open_write ----
// Careful: Fd can't be copied. Lesson section 5.4 explains which way of returning one
// compiles and which doesn't.

Fd Fd::open_read([[maybe_unused]] const std::string& path) {
    return Fd{};
}

Fd Fd::open_write([[maybe_unused]] const std::string& path) {
    return Fd{};
}

// ---- TODO 3: read_all ----

std::string Fd::read_all() const {
    return "";
}

// ---- TODO 4: write_all ----

void Fd::write_all([[maybe_unused]] std::string_view data) const {}
