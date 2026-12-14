// store.hpp: the key-value store. Provided, complete. Do not change this file.
// It's the topic 5 KvStore with two changes for this topic:
//   - set() throws StoreFull instead of returning false,
//   - get() returns std::optional<std::string_view> instead of a pointer.
#pragma once

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// Thrown by KvStore::set when a new key would go over max_keys.
class StoreFull : public std::runtime_error {
public:
    explicit StoreFull(std::size_t max_keys)
        : std::runtime_error("store full (max_keys " + std::to_string(max_keys) + ")") {}
};

class KvStore {
public:
    struct Entry {
        std::string key;
        std::string value;
    };

    explicit KvStore(std::size_t max_keys);

    // Stores value under key. An existing key keeps its position; a new key goes last.
    // Throws StoreFull if key is new and the store already holds max_keys keys.
    // Strong guarantee: if it throws, the store is unchanged.
    void set(std::string_view key, std::string_view value);

    // Removes key. Returns false if it wasn't there. The others keep their order.
    bool del(std::string_view key);

    // The value stored under key, or std::nullopt.
    // The view points into the store's own string, so it is only valid until the next
    // set() or del() on this store (either can change or move that string).
    std::optional<std::string_view> get(std::string_view key) const;

    std::size_t size() const { return entries_.size(); }
    std::size_t max_keys() const { return max_keys_; }

    // All entries, in order. Read-only.
    const std::vector<Entry>& entries() const { return entries_; }

private:
    // Index of key in entries_, or nullopt.
    std::optional<std::size_t> find_index(std::string_view key) const;

    std::vector<Entry> entries_;
    std::size_t max_keys_;
};
