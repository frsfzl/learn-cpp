// atomic_file.cpp: TODO 5. The member function definitions for your AtomicFile.
#include "atomic_file.hpp"

#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <stdexcept>
#include <system_error>

#include "fd.hpp"

AtomicFile::AtomicFile(std::string path)
    : path_(path), temp_path_(path + ".tmp"), fd_(Fd::open_write(temp_path_)), committed_(false) {}

AtomicFile::~AtomicFile() {
    if (!committed()) ::unlink(temp_path().c_str());
}

void AtomicFile::write(std::string_view data) {
    if (committed()) throw std::logic_error("Cannot write to an already committed file.");
    fd_.write_all(data);
}

void AtomicFile::commit() {
    if (committed()) throw std::logic_error("Cannot commit to an already committed file.");
    fd_.reset();
    int renamed = std::rename(temp_path().c_str(), path().c_str());
    if (renamed != 0) {
        throw std::system_error(errno, std::generic_category(), path_);
    }
    committed_ = true;
}

const std::string& AtomicFile::path() const noexcept { return path_; }
const std::string& AtomicFile::temp_path() const noexcept { return temp_path_; }
bool AtomicFile::committed() const noexcept { return committed_; }
