// atomic_file.cpp: AtomicFile from topic 6, reference version. TODO 5 makes it movable.
#include "atomic_file.hpp"

#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <stdexcept>
#include <system_error>

AtomicFile::AtomicFile(const std::string& path)
    : path_(path), temp_path_(path_ + ".tmp"), fd_(Fd::open_write(temp_path_)) {}

AtomicFile::~AtomicFile() {
    if (!committed_) {
        fd_.reset();
        ::unlink(temp_path_.c_str());
    }
}

void AtomicFile::write(std::string_view data) {
    if (committed_) {
        throw std::logic_error("AtomicFile::write: already committed");
    }
    fd_.write_all(data);
}

void AtomicFile::commit() {
    if (committed_) {
        throw std::logic_error("AtomicFile::commit: already committed");
    }
    fd_.reset();
    if (std::rename(temp_path_.c_str(), path_.c_str()) != 0) {
        throw std::system_error(errno, std::generic_category(),
                                "rename " + temp_path_ + " to " + path_);
    }
    committed_ = true;
}
