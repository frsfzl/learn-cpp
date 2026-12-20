// commands.cpp: provided, complete. Do not change this file.
#include "commands.hpp"

#include <cctype>
#include <vector>

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) {
        s.remove_suffix(1);
    }
    return s;
}

// Splits off the first word of s. s is left holding the rest, trimmed.
static std::string_view next_word(std::string_view& s) {
    s = trim(s);
    std::size_t end = s.find_first_of(" \t");
    if (end == std::string_view::npos) {
        end = s.size();
    }
    std::string_view word = s.substr(0, end);
    s = trim(s.substr(end));
    return word;
}

static std::string upper(std::string_view s) {
    std::string out{s};
    for (char& c : out) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return out;
}

Reply handle_command(KvStore& store, std::string_view line) {
    std::string_view rest = line;
    const std::string command = upper(next_word(rest));

    if (command == "SET") {
        std::string_view key = next_word(rest);
        if (key.empty() || rest.empty()) {
            return {"ERR usage: SET key value"};
        }
        try {
            store.set(key, rest);
        } catch (const StoreFull& e) {
            return {std::string{"ERR "} + e.what()};
        }
        return {"OK"};
    }
    if (command == "GET" || command == "DEL") {
        std::string_view key = next_word(rest);
        if (key.empty() || !rest.empty()) {
            return {"ERR usage: " + command + " key"};
        }
        if (command == "DEL") {
            return {store.del(key) ? "1" : "0"};
        }
        auto value = store.get(key);
        return {value ? std::string{*value} : "(nil)"};
    }
    if (command == "SIZE" || command == "QUIT") {
        if (!rest.empty()) {
            return {"ERR usage: " + command};
        }
        if (command == "QUIT") {
            return {"BYE", true};
        }
        return {std::to_string(store.size())};
    }
    return {"ERR unknown command '" + std::string{next_word(line)} + "'"};
}
