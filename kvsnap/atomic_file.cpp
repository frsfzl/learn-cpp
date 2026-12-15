// atomic_file.cpp: TODO 5. The member function definitions for your AtomicFile.
#include "atomic_file.hpp"

#include <unistd.h>

#include <cstdio>
#include <system_error>

#include "fd.hpp"

AtomicFile::AtomicFile(std::string path)
    : path_(path), fd_(Fd::open_write(path + ".tmp")), committed_(false) {}

AtomicFile::~AtomicFile() {
    int raw = fd_.release();
    ::close(raw);
    ::unlink(temp_path().data());
}

void AtomicFile::write(std::string_view data) {
    if (committed()) throw std::logic_error("Cannot write to an already commmited file.");
    fd_.write_all(data);
    committed_ = false;
}

void AtomicFile::commit() {
    if (committed()) throw std::logic_error("Cannot commit to an already commmited file.");
    int raw = fd_.release();
    ::close(raw);
    int renamed = std::rename(temp_path().data(), path().data());
    if (renamed != 0) {
        throw std::system_error(errno, std::generic_category(), path_);
    }
    committed_ = true;
}

std::string AtomicFile::path() const noexcept { return path_; }
std::string AtomicFile::temp_path() const noexcept { return path_ + ".tmp"; }
bool AtomicFile::committed() const noexcept { return committed_; }
