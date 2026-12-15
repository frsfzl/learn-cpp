// atomic_file.hpp: TODO 5. You design and write this class from scratch.
// The handout (Part B) says what it must do. Every decision is yours: the members and their
// order, which functions are const or noexcept, explicit or not, what happens to copying.
// atomic_file_test.cpp shows exactly how it gets used.
#pragma once

#include <string>

#include "fd.hpp"

class AtomicFile {
   public:
    explicit AtomicFile(std::string path);

    ~AtomicFile();

    AtomicFile(const AtomicFile&) = delete;
    AtomicFile& operator=(const AtomicFile&) = delete;

    void write(std::string_view data);
    void commit();

    std::string path() const noexcept;
    std::string temp_path() const noexcept;
    bool committed() const noexcept;

   private:
    std::string path_;
    Fd fd_;
    bool committed_;
};
