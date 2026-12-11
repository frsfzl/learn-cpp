// kvstore.cpp: a line-based key-value store (topic 3 exercise).
//
// Places you need to fill in are marked with "TODO". Read HANDOUT.md first.
// Build:
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined strutil.cpp kvstore.cpp -o kvstore

#include <iostream>
#include <string>
#include <string_view>

#include "strutil.h"

constexpr int kMaxEntries = 64;

// One key and its value. These are std::string on purpose (see written question 3).
struct Entry {
    std::string key;
    std::string value;
};

// All entries live in entries[0] .. entries[count - 1], in the order they were created.
struct Store {
    Entry entries[kMaxEntries];
    int count = 0;
};

// Provided. Prints one error message to stderr, in the required format.
// Build the message with std::string, for example:
//   error(line_no, "invalid key '" + std::string{key} + "'");
static void error(int line_no, std::string_view msg) {
    std::cerr << "line " << line_no << ": " << msg << '\n';
}

// Provided, but it has a bug. See TODO 9 in the handout. FIND uses it.
std::string_view format_entry(const Entry& e) { return e.key + ": " + e.value; }

// TODO 7: find_entry, plus any other helpers you want (creating an entry,
//         removing one while keeping the order, ...). Keys are compared with ==,
//         and they are case-sensitive.

// Handles one non-blank, non-comment line. Returns false when the program should stop.
bool handle_line(Store& store, std::string_view line, int line_no) {
    std::string_view rest = line;
    std::string_view word = next_token(rest);  // the command word, as typed
    std::string cmd = to_upper(word);          // the command word, for comparing

    // Provided as an example of the pattern every command follows:
    // pull the arguments off rest, check them, then do the work.
    if (cmd == "QUIT") {
        if (!trim(rest).empty()) {
            error(line_no, "usage: QUIT");
            return true;
        }
        std::cout << "bye\n";
        return false;
    }

    // TODO 8: SET, GET, DEL, APPEND, INCR, KEYS and FIND.
    //         Follow the spec and the error order in the handout exactly.
    (void)store;

    error(line_no, "unknown command '" + std::string{word} + "'");
    return true;
}

int main() {
    Store store;

    // TODO 6: read standard input one whole line at a time with std::getline.
    //   - Count lines, starting at 1, including blank and comment lines.
    //   - Trim each line. Skip it if it is empty or starts with '#'.
    //   - Otherwise pass it to handle_line. Stop when handle_line returns false.
    (void)handle_line;  // remove this line once you call handle_line

    return 0;
}
