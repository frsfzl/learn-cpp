// kvstore.cpp: a line-based key-value store (topic 3 exercise).
//
// Places you need to fill in are marked with "TODO". Read HANDOUT.md first.
// Build:
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined strutil.cpp kvstore.cpp -o kvstore

#include <iostream>
#include <iterator>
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
// The bug was that e.key + ": " + e.value builds a temporary std::string. The returend  string_view
// pointed into that temporary buffer, but the temporary is destroyed at the end of the return
// statement, so the called got a view of freed memory.
std::string format_entry(const Entry& e) { return e.key + ": " + e.value; }

// TODO 7: find_entry, plus any other helpers you want (creating an entry,
//         removing one while keeping the order, ...). Keys are compared with ==,
//         and they are case-sensitive.

// I chose the return type because I wanted the struct itself not copy and needed a way to represent
// nothing through nullptr. I chose a reference to store because I don't want to copy the whole
// thing. I chose a const string view for key because I didn't need to change it and I didn't want
// to copy the whole thing and I don't need to change it.
Entry* find_entry(Store& store, const std::string_view key) {
    for (int i = 0; i < store.count; ++i) {
        if (store.entries[i].key == key) {
            return &store.entries[i];
        }
    }
    return nullptr;
}

// I chose the return type because I wanted the struct itself and not a copy plus a way to represent
// nothing. I chose two string views because I didnt want to copy the whole string, because I wasn't
// editing it, but needed to make them not constant because I needed to assign to not constant
// strings
Entry* find_or_create_entry(Store& store, std::string_view key, std::string_view value) {
    Entry* e = find_entry(store, key);
    if (e) {
        e->value = value;
        return e;
    }
    if (store.count + 1 > kMaxEntries) {
        return nullptr;
    }
    std::string k{key};
    std::string v{value};
    store.entries[store.count] = Entry{k, v};
    ++store.count;
    return &store.entries[store.count - 1];
}

// I choose boolean return type here because its the best way to check the yes or no questions of
// whether an entry got removed or not. The parameters for the same reason as find_entry.
bool remove_entry(Store& store, std::string_view key) {
    for (int i = 0; i < store.count; ++i) {
        if (store.entries[i].key == key) {
            for (int j = i; j < store.count - 1; ++j) {
                store.entries[j] = store.entries[j + 1];
            }
            --store.count;
            return true;
        }
    }
    return false;
}

bool check_key(std::string_view key, int line_no) {
    if (!is_valid_key(key)) {
        error(line_no, "invalid key '" + std::string{key} + "'");
        return false;
    }
    return true;
}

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
    else if (cmd == "SET") {
        std::string_view key = next_token(rest);
        std::string_view value = trim(rest);
        if (key.empty() || value.empty()) {
            error(line_no, "usage: SET key value");
            return true;
        }
        if (!check_key(key, line_no)) {
            return true;
        }
        Entry* e = find_or_create_entry(store, key, value);
        if (!e) {
            error(line_no, "store full");
            return true;
        }
        std::cout << "OK\n";
        return true;

    } else if (cmd == "GET") {
        std::string_view key = next_token(rest);
        if (key.empty() || !trim(rest).empty()) {
            error(line_no, "usage: GET key");
            return true;
        }
        if (!check_key(key, line_no)) {
            return true;
        }
        Entry* e = find_entry(store, key);
        if (!e) {
            std::cout << "(nil)\n";
            return true;
        }

        std::cout << e->value << "\n";
        return true;

    } else if (cmd == "DEL") {
        std::string_view key = next_token(rest);
        if (key.empty() || !trim(rest).empty()) {
            error(line_no, "usage: DEL key");
            return true;
        }
        if (!check_key(key, line_no)) {
            return true;
        }
        bool removed = remove_entry(store, key);
        std::cout << removed << "\n";
        return true;

    } else if (cmd == "KEYS") {
        std::string_view prefix{next_token(rest)};
        if (!trim(rest).empty()) {
            error(line_no, "usage: KEYS [prefix]");
            return true;
        }
        int found = 0;
        for (int i = 0; i < store.count; ++i) {
            if (store.entries[i].key.starts_with(prefix)) {
                std::cout << store.entries[i].key << "\n";
                ++found;
            }
        }
        std::cout << "(" << found << " found)\n";
        return true;
    } else if (cmd == "APPEND") {
        std::string_view key = next_token(rest);
        std::string_view value = trim(rest);
        if (key.empty() || value.empty()) {
            error(line_no, "usage: APPEND key value");
            return true;
        }
        if (!check_key(key, line_no)) return true;

        Entry* e = find_entry(store, key);
        if (!e) {
            e = find_or_create_entry(store, key, value);
            if (!e) {
                error(line_no, "store full");
                return true;
            }
            std::cout << e->value.size() << "\n";
            return true;
        }
        e->value += " ";
        e->value += value;
        std::cout << e->value.size() << "\n";
        return true;
    } else if (cmd == "INCR") {
        std::string_view key = next_token(rest);
        std::string_view amt = next_token(rest);
        if (key.empty() || !trim(rest).empty()) {
            error(line_no, "usage: INCR key [amount]");
            return true;
        }

        if (!check_key(key, line_no)) return true;

        int amount = 1;
        if (!amt.empty()) {
            bool converted = parse_int(amt, amount);
            if (!converted) {
                error(line_no, "amount is not an integer");
                return true;
            }
        }

        Entry* e = find_entry(store, key);
        if (!e) {
            e = find_or_create_entry(store, key, std::to_string(amount));
            if (!e) {
                error(line_no, "store full");
                return true;
            }
            std::cout << amount << "\n";
            return true;
        }

        int value;
        bool converted = parse_int(e->value, value);
        if (!converted) {
            error(line_no, "value is not an integer");
            return true;
        }
        e->value = std::to_string(value + amount);
        std::cout << e->value << "\n";
        return true;

    } else if (cmd == "FIND") {
        if (trim(rest).empty()) {
            error(line_no, "usage: FIND text");
            return true;
        }
        int found = 0;
        for (int i = 0; i < store.count; ++i) {
            if (store.entries[i].value.find(trim(rest)) != std::string::npos) {
                std::cout << format_entry(store.entries[i]) << "\n";
                ++found;
            }
        }
        std::cout << "(" << found << " found)" << "\n";
        return true;
    }

    error(line_no, "unknown command '" + std::string{word} + "'");
    return true;
}

int main() {
    Store store;

    // TODO 6: read standard input one whole line at a time with std::getline.
    //   - Count lines, starting at 1, including blank and comment lines.
    //   - Trim each line. Skip it if it is empty or starts with '#'.
    //   - Otherwise pass it to handle_line. Stop when handle_line returns false.
    std::string line;
    int line_no = 0;
    while (std::getline(std::cin, line)) {
        ++line_no;
        std::string_view text = line;
        text = trim(text);
        if (text.empty() || text.starts_with('#')) {
            continue;
        }
        if (!handle_line(store, text, line_no)) {
            break;
        }
    }

    return 0;
}
