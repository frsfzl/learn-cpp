// config.cpp: TODO 8. Write load_config. The handout (Part C) has the file format and the
// exact error messages. The tests in tests/04 to tests/07 and tests/12 to tests/14 check them.
//
// Tools you have: read_text_file (snapshot.hpp), split_lines, trim, to_lower and parse_long
// (parse.hpp), and ParseError (errors.hpp). You may add static helper functions above
// load_config if it gets long.

#include "config.hpp"

#include <optional>
#include <stdexcept>
#include <string_view>

#include "errors.hpp"
#include "parse.hpp"
#include "snapshot.hpp"

Config load_config([[maybe_unused]] const std::string& path) {
    throw std::logic_error("load_config is not written yet (TODO 8)");
}
