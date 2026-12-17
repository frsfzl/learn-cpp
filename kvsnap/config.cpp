// config.cpp: TODO 8. Write load_config. The handout (Part C) has the file format and the
// exact error messages. The tests in tests/04 to tests/07 and tests/12 to tests/14 check them.
//
// Tools you have: read_text_file (snapshot.hpp), split_lines, trim, to_lower and parse_long
// (parse.hpp), and ParseError (errors.hpp). You may add static helper functions above
// load_config if it gets long.

#include "config.hpp"

#include <optional>
#include <string_view>

#include "errors.hpp"
#include "parse.hpp"
#include "snapshot.hpp"

Config load_config(const std::string& path) {
    Config config{};
    std::string text = read_text_file(path);
    std::vector<std::string_view> lines = split_lines(text);
    bool has_port = false;
    bool has_snapshot = false;
    bool has_journal = false;
    bool has_max_keys = false;
    int line_no = 0;
    for (auto line : lines) {
        ++line_no;
        std::string_view trimmed_line = trim(line);
        if (trimmed_line.empty() || trimmed_line.starts_with('#')) {
            continue;
        }

        std::size_t equals = trimmed_line.find('=');
        if (equals == std::string_view::npos) {
            throw ParseError(path, line_no, "expected key = value");
        }
        std::string key = to_lower(trim(trimmed_line.substr(0, equals)));
        std::string_view value = trim(trimmed_line.substr(equals + 1));
        if (key.empty()) {
            throw ParseError(path, line_no, "empty key");
        }
        if (value.empty()) {
            throw ParseError(path, line_no, "empty value for '" + key + "'");
        }
        if (key != "port" && key != "snapshot" && key != "journal" && key != "max_keys") {
            throw ParseError(path, line_no, "unknown key '" + key + "'");
        }
        if ((key == "port" && has_port) || (key == "snapshot" && has_snapshot) ||
            (key == "journal" && has_journal) || (key == "max_keys" && has_max_keys)) {
            throw ParseError(path, line_no, "duplicate key '" + key + "'");
        }
        if (key == "port") {
            std::optional<long> port = parse_long(value);
            if (!port.has_value() || *port < 1 || *port > 65535) {
                throw ParseError(path, line_no, "port must be an integer from 1 to 65535");
            }
            config.port = port.value();
            has_port = true;
        } else if (key == "snapshot") {
            config.snapshot = value;
            has_snapshot = true;
        } else if (key == "journal") {
            config.journal = value;
            has_journal = true;
        } else if (key == "max_keys") {
            std::optional<long> max_keys = parse_long(value);
            if (!max_keys.has_value() || max_keys < 1 || max_keys > 10000) {
                throw ParseError(path, line_no, "max_keys must be an integer from 1 to 10000");
            }
            config.max_keys = max_keys.value();
            has_max_keys = true;
        }
    }

    if (!has_port) {
        throw ParseError(path, 0, "missing key 'port'");
    }
    if (!has_snapshot) {
        throw ParseError(path, 0, "missing key 'snapshot'");
    }
    if (!has_journal) {
        throw ParseError(path, 0, "missing key 'journal'");
    }

    return config;
}
