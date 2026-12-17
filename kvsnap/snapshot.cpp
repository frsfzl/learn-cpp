// snapshot.cpp: the file-level work of kvsnap. TODOs 10 to 14.

#include "snapshot.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <iostream>
#include <optional>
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
    Fd fd{Fd::open_read(path)};
    try {
        return fd.read_all();
    } catch (const std::system_error& e) {
        throw std::system_error(e.code(), path + ": read");
    }
}

// TODO 11: write this. Call read_text_file; if it throws a std::system_error whose code is
// "no such file or directory", return std::nullopt. Any other exception must keep going up
// to the caller unchanged. Lesson section 8.5 (catching one kind of error, rethrowing).
std::optional<std::string> read_if_exists(const std::string& path) {
    try {
        return read_text_file(path);
    } catch (const std::system_error& e) {
        if (e.code() == std::errc::no_such_file_or_directory) {
            return std::nullopt;
        } else {
            throw;
        }
    }
}

// TODO 12: write this. Handout Part D has the snapshot format and the error to throw.
std::optional<std::size_t> load_snapshot(const std::string& path, KvStore& store) {
    std::size_t keys = 0;
    std::optional<std::string> snapshot = read_if_exists(path);
    if (!snapshot.has_value()) return std::nullopt;
    int line_no = 0;
    std::vector<std::string_view> lines = split_lines(snapshot.value());
    for (auto line : lines) {
        ++line_no;
        std::vector<std::string_view> words = split_words(line);
        if (words.size() != 2) {
            throw ParseError(path, line_no, "bad snapshot line");
        }
        store.set(words[0], words[1]);
        ++keys;
    }
    return keys;
}

// TODO 13: this function is provided, but it has two planted bugs. Both are lifetime bugs:
// a view that outlives the characters it points at. tests/01-basic exposes both (one at a
// time). Fix them without changing what the function prints.
ReplayStats replay_journal(const std::string& path, KvStore& store) {
    ReplayStats stats;
    int line_number = 0;
    std::string text = read_if_exists(path).value_or("");
    for (std::string_view line : split_lines(text)) {
        ++line_number;
        std::vector<std::string_view> words = split_words(line);
        if (words.empty()) {
            continue;
        }
        if (words.size() == 3 && words[0] == "SET") {
            std::optional<std::string> old{store.get(words[1])};
            store.set(words[1], words[2]);
            if (old && *old != words[2]) {
                std::cout << "changed " << words[1] << ": " << *old << " -> " << words[2] << '\n';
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
void write_snapshot(const std::string& path, const KvStore& store) {
    AtomicFile file{path};

    for (auto& e : store.entries()) {
        file.write(e.key + " " + e.value + "\n");
    }

    file.commit();
}
