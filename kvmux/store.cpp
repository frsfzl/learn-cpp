// store.cpp: provided, complete. Do not change this file.
#include "store.hpp"

KvStore::KvStore(std::size_t max_keys) : max_keys_(max_keys) {}

std::optional<std::size_t> KvStore::find_index(std::string_view key) const {
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].key == key) {
            return i;
        }
    }
    return std::nullopt;
}

void KvStore::set(std::string_view key, std::string_view value) {
    if (auto index = find_index(key)) {
        entries_[*index].value = value;
        return;
    }
    if (entries_.size() >= max_keys_) {
        throw StoreFull{max_keys_};
    }
    entries_.push_back(Entry{std::string{key}, std::string{value}});
}

bool KvStore::del(std::string_view key) {
    auto index = find_index(key);
    if (!index) {
        return false;
    }
    entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(*index));
    return true;
}

std::optional<std::string_view> KvStore::get(std::string_view key) const {
    auto index = find_index(key);
    if (!index) {
        return std::nullopt;
    }
    return entries_[*index].value;
}
