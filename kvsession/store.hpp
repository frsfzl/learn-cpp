// store.h: the key-value store (Part B, TODO 6).
//
// Keys and values are strings. The store keeps keys in the order they were first added,
// and holds at most max_keys of them. The store keeps its OWN copies of keys and values:
// nothing it holds may point into the caller's strings.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

class KvStore {
   public:
    // TODO 6a: declare the constructor. It takes one std::size_t, the maximum number of keys
    //          (0 is allowed: the store is then always full). Decide whether it should be
    //          explicit (lesson section 6), and write your reason in a comment above it.
    //

    explicit KvStore(std::size_t max_keys);

    // If key exists, replaces its value (the key keeps its position) and returns true.
    // Otherwise, if the store is full, changes nothing and returns false.
    // Otherwise adds key with value at the end and returns true.
    bool set(std::string_view key, std::string_view value);

    // Returns a pointer to key's value, or nullptr if key isn't in the store.
    // The pointer points into the store, so it is invalid after the next set or del.
    const std::string* get(std::string_view key) const;

    // Removes key and its value. The other keys keep their order.
    // Returns false if key wasn't in the store.
    bool del(std::string_view key);

    std::size_t size() const;      // number of keys
    std::size_t max_keys() const;  // the constructor's argument

    // Every key, in order, as a new vector.
    std::vector<std::string> keys() const;

    // TODO 6b: some of the five functions above don't change the store, but I removed the
    //          const that says so. Put it back on exactly those (lesson section 4).

   private:
    // TODO 6c: the data. Use a private nested struct Entry with a key and a value
    //          (both std::string), a std::vector<Entry>, and a std::size_t for max_keys.
    //          Use trailing underscores for member names (entries_, max_keys_).
    //          Also declare one private helper that every public function can share:
    //            std::size_t find_index(std::string_view key) ...;
    //          It returns the index of key in the vector, or the vector's size if key
    //          isn't there. Should it be const?

    struct Entry {
        std::string key;
        std::string value;
    };

    std::vector<Entry> entries_;
    std::size_t max_keys_;

    std::size_t find_index(std::string_view key) const;
};
