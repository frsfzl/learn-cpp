// atomic_file.cpp: AtomicFile from topic 6, reference version. TODO 5 makes it movable.
#include "atomic_file.hpp"

#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <stdexcept>
#include <system_error>
#include <utility>

AtomicFile::AtomicFile(const std::string& path)
    : path_(std::move(path)), temp_path_(path + ".tmp"), fd_(Fd::open_write(temp_path_)) {}

AtomicFile::~AtomicFile() {
    if (pending_) {
        fd_.reset();
        ::unlink(temp_path_.c_str());
    }
}

AtomicFile::AtomicFile(AtomicFile&& other) noexcept
    : path_(std::move(other.path_)),
      temp_path_(std::move(other.temp_path_)),
      fd_(std::move(other.fd_)),
      committed_(std::exchange(other.committed_, false)),
      pending_(std::exchange(other.pending_, false)) {}

AtomicFile& AtomicFile::operator=(AtomicFile&& other) noexcept {
    if (this != &other) {
        if (pending_) {
            fd_.reset();
            ::unlink(temp_path_.c_str());
        }
        fd_ = std::move(other.fd_);
        path_ = std::move(other.path_);
        temp_path_ = std::move(other.temp_path_);
        pending_ = std::exchange(other.pending_, false);
        committed_ = std::exchange(other.committed_, false);
    }
    return *this;
}

void AtomicFile::write(std::string_view data) {
    if (!pending_) {
        throw std::logic_error("AtomicFile::write: no pending temp file (committed or moved-from)");
    }
    fd_.write_all(data);
}

void AtomicFile::commit() {
    if (!pending_) {
        throw std::logic_error(
            "AtomicFile::commit: no pending temp file (committed or moved-from)");
    }
    fd_.reset();
    if (std::rename(temp_path_.c_str(), path_.c_str()) != 0) {
        throw std::system_error(errno, std::generic_category(),
                                "rename " + temp_path_ + " to " + path_);
    }
    committed_ = true;
    pending_ = false;
}
