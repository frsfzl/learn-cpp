// store.cpp: the key-value store (Part B, TODO 7).
// Build and test:
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined store.cpp store_test.cpp -o
//   store_test

#include "store.hpp"

#include <algorithm>
#include <cstddef>

#include "conversions.hpp"

// TODO 7: define the constructor, find_index, and the six public functions here.
//   - Every function that looks for a key uses find_index. No other loop searches.
//   - del uses erase (topic 4). You'll need to turn the index into an iterator:
//     entries_.begin() + static_cast<std::ptrdiff_t>(i).
//   - Remember that the definition must repeat const: std::size_t KvStore::size() const { ... }

KvStore::KvStore(std::size_t max_keys) : entries_(), max_keys_(max_keys) {}

std::size_t KvStore::find_index(std::string_view key) const {
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].key == key) return i;
    }
    return entries_.size();
}

bool KvStore::set(std::string_view key, std::string_view value) {
    std::size_t index = find_index(key);
    if (index != entries_.size()) {
        entries_[index].value = value;
        return true;
    }

    if (size() >= max_keys()) return false;

    entries_.push_back(Entry{std::string(key), std::string(value)});
    return true;
}

const std::string* KvStore::get(std::string_view key) const {
    std::size_t index = find_index(key);
    if (index == entries_.size()) {
        return nullptr;
    }

    return &entries_[index].value;
}

bool KvStore::del(std::string_view key) {
    std::size_t index = find_index(key);
    if (index == entries_.size()) {
        return false;
    }
    entries_.erase(entries_.begin() + index);
    return true;
}

std::size_t KvStore::size() const { return entries_.size(); }
std::size_t KvStore::max_keys() const { return max_keys_; }

std::vector<std::string> KvStore::keys() const {
    std::vector<std::string> k;
    for (std::size_t i = 0; i < size(); ++i) {
        k.push_back(entries_[i].key);
    }
    return k;
}
