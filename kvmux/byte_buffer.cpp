// byte_buffer.cpp: TODO 4. The member function definitions for your ByteBuffer.
#include "byte_buffer.hpp"

#include <cstring>
#include <stdexcept>
#include <string_view>
#include <utility>

ByteBuffer::ByteBuffer(std::string_view bytes) : size_(bytes.size()), capacity_(bytes.size()) {
    if (!bytes.empty()) {
        bytes_ = new char[capacity_];
        ++allocations_;
        std::memcpy(bytes_, bytes.data(), bytes.size());
    }
}

ByteBuffer::~ByteBuffer() { delete[] bytes_; }

ByteBuffer::ByteBuffer(const ByteBuffer& other) : size_(other.size()), capacity_(other.size()) {
    if (!other.view().empty()) {
        bytes_ = new char[other.size()];
        ++allocations_;
        std::memcpy(bytes_, other.view().data(), other.size());
    }
}

ByteBuffer& ByteBuffer::operator=(const ByteBuffer& other) {
    ByteBuffer copy{other};
    std::swap(size_, copy.size_);
    std::swap(capacity_, copy.capacity_);
    std::swap(bytes_, copy.bytes_);
    return *this;
}

ByteBuffer::ByteBuffer(ByteBuffer&& other) noexcept
    : bytes_(std::exchange(other.bytes_, nullptr)),
      size_(std::exchange(other.size_, 0)),
      capacity_(std::exchange(other.capacity_, 0)) {}

ByteBuffer& ByteBuffer::operator=(ByteBuffer&& other) noexcept {
    if (this != &other) {
        delete[] bytes_;
        bytes_ = std::exchange(other.bytes_, nullptr);
        size_ = std::exchange(other.size_, 0);
        capacity_ = std::exchange(other.capacity_, 0);
    }
    return *this;
}

void ByteBuffer::append(std::string_view bytes) {
    std::size_t needed = size_ + bytes.size();
    if (needed > capacity_) {
        std::size_t new_capacity = capacity_ * 2;
        if (new_capacity < 16) {
            new_capacity = 16;
        }
        if (new_capacity < needed) {
            new_capacity = needed;
        }
        char* fresh = new char[new_capacity];
        for (std::size_t i = 0; i < size_; ++i) {
            fresh[i] = bytes_[i];
        }
        std::memcpy(fresh + size_, bytes.data(), bytes.size());
        delete[] bytes_;
        bytes_ = fresh;
        ++allocations_;
        capacity_ = new_capacity;
        size_ += bytes.size();
        return;
    }
    if (!bytes.empty()) {
        std::memcpy(bytes_ + size_, bytes.data(), bytes.size());
        size_ += bytes.size();
    }
}
void ByteBuffer::consume(std::size_t n) {
    if (n > size()) {
        throw std::out_of_range("n is greater than the size");
    }
    if (size_ > 0) {
        std::memmove(bytes_, bytes_ + n, size_ - n);
        size_ -= n;
    }
}

void ByteBuffer::clear() noexcept { size_ = 0; }

std::string_view ByteBuffer::view() const noexcept { return {bytes_, size_}; }
std::size_t ByteBuffer::size() const noexcept { return size_; }
std::size_t ByteBuffer::capacity() const noexcept { return capacity_; }
bool ByteBuffer::empty() const noexcept { return size_ == 0; }

long ByteBuffer::allocation_count() noexcept { return allocations_; }
