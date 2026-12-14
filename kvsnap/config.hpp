// config.hpp: reading kvsnap.conf. Provided. Do not change this file. You write
// load_config in config.cpp (TODO 8).
#pragma once

#include <string>

// The settings kvsnap needs. Your server will read the same file later, which is why port
// is here even though kvsnap doesn't use it.
struct Config {
    int port = 0;
    std::string snapshot;
    std::string journal;
    int max_keys = 100;
};

// Reads and checks the config file at path. See the handout for the format.
// Throws ParseError for anything wrong inside the file, and std::system_error if the
// file can't be read at all.
Config load_config(const std::string& path);
