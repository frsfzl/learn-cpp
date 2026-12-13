// store_test.cpp: unit tests for KvStore. Provided. Do not change this file.
// Build:
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined store.cpp store_test.cpp -o
//   store_test

#include "store.hpp"

#include <iostream>
#include <string>
#include <vector>

static int failures = 0;

static void check(bool ok, const char* what) {
    if (!ok) {
        std::cerr << "FAILED: " << what << '\n';
        ++failures;
    }
}

// Takes the store by const reference, so it can only call const member functions.
static bool has_value(const KvStore& store, std::string_view key, std::string_view value) {
    const std::string* found = store.get(key);
    return found != nullptr && *found == value;
}

static std::string joined_keys(const KvStore& store) {
    std::string out;
    for (const auto& k : store.keys()) {
        out += k;
        out += ',';
    }
    return out;
}

static void test_basics() {
    KvStore store{3};
    const KvStore& view = store;

    check(view.size() == 0, "new store is empty");
    check(view.max_keys() == 3, "max_keys is what the constructor got");
    check(view.get("a") == nullptr, "get on empty store is nullptr");
    check(view.keys().empty(), "keys of empty store");

    check(store.set("a", "1"), "set new key a");
    check(store.set("b", "2"), "set new key b");
    check(view.size() == 2, "two keys");
    check(has_value(store, "a", "1"), "a is 1");
    check(has_value(store, "b", "2"), "b is 2");
    check(view.get("A") == nullptr, "keys are case-sensitive");

    check(store.set("a", "one"), "overwrite a");
    check(view.size() == 2, "overwrite doesn't add a key");
    check(has_value(store, "a", "one"), "a is now 'one'");
    check(joined_keys(store) == "a,b,", "overwrite keeps the key's position");
}

static void test_full() {
    KvStore store{2};
    check(store.set("x", "1") && store.set("y", "2"), "fill a store of 2");
    check(!store.set("z", "3"), "third new key is refused");
    check(store.size() == 2 && store.get("z") == nullptr, "refused key was not added");
    check(store.set("x", "10"), "overwriting works while full");
    check(has_value(store, "x", "10"), "x is 10");

    KvStore none{0};
    check(!none.set("k", "v"), "a store with max_keys 0 is always full");
}

static void test_del() {
    KvStore store{5};
    store.set("a", "1");
    store.set("b", "2");
    store.set("c", "3");
    store.set("d", "4");

    check(!store.del("zz"), "del of missing key is false");
    check(store.del("b"), "del b");
    check(store.get("b") == nullptr, "b is gone");
    check(joined_keys(store) == "a,c,d,", "del keeps the order of the rest");
    check(has_value(store, "c", "3") && has_value(store, "d", "4"), "values after del");
    check(!store.del("b"), "del b again is false");

    check(store.del("a") && store.del("d"), "del first and last");
    check(joined_keys(store) == "c,", "only c left");
    check(store.set("b", "new"), "re-add b");
    check(joined_keys(store) == "c,b,", "re-added key goes at the end");
}

static void test_strings_are_copied() {
    KvStore store{2};
    {
        std::string key = "temporary-key-longer-than-sso-buffer";
        std::string value = "temporary-value-longer-than-sso-buffer";
        store.set(key, value);
        key[0] = 'X';
        value[0] = 'X';
    }  // key and value are destroyed here
    check(has_value(store, "temporary-key-longer-than-sso-buffer",
                    "temporary-value-longer-than-sso-buffer"),
          "store keeps its own copies of keys and values");
}

int main() {
    test_basics();
    test_full();
    test_del();
    test_strings_are_copied();

    if (failures == 0) {
        std::cout << "All KvStore tests passed\n";
        return 0;
    }
    std::cout << failures << " KvStore test(s) failed\n";
    return 1;
}
