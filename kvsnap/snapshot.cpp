// snapshot.cpp: the file-level work of kvsnap. TODOs 10 to 14.

#include "snapshot.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <cerrno>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <vector>

#include "atomic_file.hpp"
#include "errors.hpp"
#include "fd.hpp"
#include "parse.hpp"

// TODO 10: this works on the happy path, but it is written the C way and it leaks the file
// descriptor on some paths out of the function. Find every such path (written question 1),
// then rewrite the function with your Fd so that it can't leak. Keep the same error
// messages (snapshot.hpp). The rewrite is much shorter than this.
std::string read_text_file(const std::string& path) {
    int fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) {
        throw std::system_error(errno, std::generic_category(), path);
    }
    std::string text;
    char chunk[4096];
    while (true) {
        ssize_t n = ::read(fd, chunk, sizeof chunk);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            throw std::system_error(errno, std::generic_category(), path + ": read");
        }
        if (n == 0) {
            break;
        }
        text.append(chunk, static_cast<std::size_t>(n));
    }
    ::close(fd);
    return text;
}

// TODO 11: write this. Call read_text_file; if it throws a std::system_error whose code is
// "no such file or directory", return std::nullopt. Any other exception must keep going up
// to the caller unchanged. Lesson section 8.5 (catching one kind of error, rethrowing).
std::optional<std::string> read_if_exists([[maybe_unused]] const std::string& path) {
    return std::nullopt;
}

// TODO 12: write this. Handout Part D has the snapshot format and the error to throw.
std::optional<std::size_t> load_snapshot([[maybe_unused]] const std::string& path,
                                         [[maybe_unused]] KvStore& store) {
    return std::nullopt;
}

// TODO 13: this function is provided, but it has two planted bugs. Both are lifetime bugs:
// a view that outlives the characters it points at. tests/01-basic exposes both (one at a
// time). Fix them without changing what the function prints.
ReplayStats replay_journal(const std::string& path, KvStore& store) {
    ReplayStats stats;
    int line_number = 0;
    for (std::string_view line : split_lines(read_if_exists(path).value_or(""))) {
        ++line_number;
        std::vector<std::string_view> words = split_words(line);
        if (words.empty()) {
            continue;
        }
        if (words.size() == 3 && words[0] == "SET") {
            std::optional<std::string_view> old = store.get(words[1]);
            store.set(words[1], words[2]);
            if (old && *old != words[2]) {
                std::cout << "changed " << words[1] << ": " << *old << " -> " << words[2]
                          << '\n';
            }
            ++stats.applied;
        } else if (words.size() == 2 && words[0] == "DEL") {
            store.del(words[1]);
            ++stats.applied;
        } else {
            std::cerr << "kvsnap: " << path << ":" << line_number << ": skipped bad line\n";
            ++stats.skipped;
        }
    }
    return stats;
}

// TODO 14: write this, using your AtomicFile. It should be short. Think about what happens
// if a write throws halfway through: which destructor cleans up, and what does the old
// snapshot look like afterwards?
void write_snapshot([[maybe_unused]] const std::string& path,
                    [[maybe_unused]] const KvStore& store) {}
