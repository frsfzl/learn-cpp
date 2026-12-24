// atomic_file.hpp: AtomicFile from topic 6, reference version. TODO 5 makes it movable.
//
// You designed this class yourself in topic 6. This is a reference version, so that the
// tests and kvmux don't depend on one particular person's member names. If you'd rather
// carry on with your own, paste yours in: everything here matches the topic 6 tests.
//
// TODO 5 (handout Part C):
//   a) Make the constructor take its path BY VALUE and move it into path_ (lesson 12.4).
//   b) Make the class movable: declare and write a move constructor and move assignment.
//      Decide what a moved-from AtomicFile is, and make sure its destructor, write() and
//      commit() behave the way atomic_file_test.cpp expects. You will probably need to
//      change more than just the two new functions.
#pragma once

#include <string>
#include <string_view>

#include "fd.hpp"

class AtomicFile {
   public:
    // Opens path + ".tmp" for writing. Throws std::system_error ("PATH.tmp: reason").ething to copy
    // depends on the new bytes. So when the
    explicit AtomicFile(const std::string& path);

    // If not committed: closes and deletes the temp file. The file at path is untouched.
    ~AtomicFile();

    AtomicFile(const AtomicFile&) = delete;
    AtomicFile& operator=(const AtomicFile&) = delete;

    AtomicFile(AtomicFile&&) noexcept;
    AtomicFile& operator=(AtomicFile&&) noexcept;

    // Appends data to the temp file. Throws std::logic_error after commit().
    void write(std::string_view data);

    // Closes the temp file and renames it over path. Throws std::logic_error if already
    // committed, std::system_error if the rename fails (the temp file is then removed by
    // the destructor).
    void commit();

    const std::string& path() const noexcept { return path_; }
    const std::string& temp_path() const noexcept { return temp_path_; }
    bool committed() const noexcept { return committed_; }

   private:
    // temp_path_ is initialized from path_, and fd_ from temp_path_, so this order matters.
    std::string path_;
    std::string temp_path_;
    Fd fd_;
    bool committed_ = false;
    bool pending_ = true;
};
