// parse.cpp: text helpers. Provided, except TODO 6 (parse_long) and a planted bug (TODO 7).
#include "parse.hpp"

#include <cctype>
#include <charconv>
#include <system_error>

static bool is_space(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

std::string_view trim(std::string_view s) {
    while (!s.empty() && is_space(s.front())) {
        s.remove_prefix(1);
    }
    while (!s.empty() && is_space(s.back())) {
        s.remove_suffix(1);
    }
    return s;
}

std::vector<std::string_view> split_words(std::string_view s) {
    std::vector<std::string_view> words;
    std::size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && is_space(s[i])) {
            ++i;
        }
        std::size_t start = i;
        while (i < s.size() && !is_space(s[i])) {
            ++i;
        }
        if (i > start) {
            words.push_back(s.substr(start, i - start));
        }
    }
    return words;
}

std::vector<std::string_view> split_lines(std::string_view text) {
    std::vector<std::string_view> lines;
    while (!text.empty()) {
        std::size_t newline = text.find('\n');
        if (newline == std::string_view::npos) {
            lines.push_back(text);
            break;
        }
        lines.push_back(text.substr(0, newline));
        text.remove_prefix(newline + 1);
    }
    return lines;
}

// TODO 7: this function has a planted bug. parse_test finds it.
std::string to_lower(std::string_view s) {
    std::string out{s};
    for (auto& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

// TODO 6: write this. Use std::from_chars (topic 3 lesson; topic 6 lesson section 8.3), and
// return std::nullopt for every bad case listed in parse.hpp.
std::optional<long> parse_long(std::string_view s) {
    long parsed;
    std::from_chars_result r = std::from_chars(s.data(), s.data() + s.size(), parsed);
    if (r.ec == std::errc() && r.ptr == s.data() + s.size()) {
        return parsed;
    }
    return std::nullopt;
}
