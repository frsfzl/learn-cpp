// snapshot.hpp: reading files, loading the snapshot, replaying the journal, writing the
// new snapshot. Provided. Do not change this file. snapshot.cpp has TODOs 10 to 14.
#pragma once

#include <cstddef>
#include <optional>
#include <string>

#include "store.hpp"

// The whole contents of the file at path.
// Throws std::system_error if the file can't be opened (what(): "PATH: reason") or read
// (what(): "PATH: read: reason").
std::string read_text_file(const std::string& path);

// Like read_text_file, but a file that doesn't exist is not an error: returns std::nullopt.
// Every other failure still throws.
std::optional<std::string> read_if_exists(const std::string& path);

// Loads "key value" lines from the snapshot file at path into store.
// Returns the number of keys loaded, or std::nullopt if there is no snapshot file.
// Throws ParseError for a bad line, StoreFull if there are too many keys.
std::optional<std::size_t> load_snapshot(const std::string& path, KvStore& store);

struct ReplayStats {
    int applied = 0;  // SET and DEL lines applied
    int skipped = 0;  // bad lines skipped
};

// Applies the journal at path to store. A missing journal counts as empty. Prints a
// "changed" line to std::cout for every SET that changes an existing key's value, and a
// warning to std::cerr for every bad line. Throws StoreFull if a SET needs a new key and
// the store is full.
ReplayStats replay_journal(const std::string& path, KvStore& store);

// Writes every entry of store to path as "key value" lines, atomically: either the whole
// new snapshot replaces the old file, or (on any exception) the old file is left untouched.
void write_snapshot(const std::string& path, const KvStore& store);
