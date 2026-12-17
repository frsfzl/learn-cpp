// main.cpp: kvsnap, the snapshot compactor. Provided, but main's catch blocks have two
// planted bugs (TODO 9). The compiler warns about both; the tests show both.
//
// Usage: ./kvsnap CONFIG
// Build: see run_tests.sh, which builds and tests everything.

#include <iostream>
#include <string>
#include <system_error>

#include "config.hpp"
#include "snapshot.hpp"
#include "store.hpp"

// Everything kvsnap does. Any failure is an exception, and they all end up in main.
static void run(const std::string& config_path) {
    const Config config = load_config(config_path);
    KvStore store{static_cast<std::size_t>(config.max_keys)};

    if (auto loaded = load_snapshot(config.snapshot, store)) {
        std::cout << "loaded " << *loaded << " keys from " << config.snapshot << '\n';
    } else {
        std::cout << "no snapshot at " << config.snapshot << ", starting empty\n";
    }

    ReplayStats stats = replay_journal(config.journal, store);
    std::cout << "journal: " << stats.applied << " applied, " << stats.skipped << " skipped\n";

    write_snapshot(config.snapshot, store);
    std::cout << "wrote " << store.size() << " keys to " << config.snapshot << '\n';
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "usage: kvsnap CONFIG\n";
        return 2;
    }
    try {
        run(argv[1]);
    } catch (const std::system_error& e) {
        // System errors also show the errno number, which helps when searching for the cause.
        std::cerr << "kvsnap: " << e.what() << " (errno " << e.code().value() << ")\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "kvsnap: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
