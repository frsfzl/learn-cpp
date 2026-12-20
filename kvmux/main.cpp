// main.cpp: kvmux. Provided, complete. Do not change this file.
//
// Usage: ./kvmux CHUNK SNAPSHOT CLIENT...
// Build: see run_tests.sh.

#include <charconv>
#include <iostream>
#include <string>
#include <system_error>
#include <vector>

#include "mux.hpp"

constexpr std::size_t kMaxKeys = 10;   // small, so a test can fill the store
constexpr std::size_t kMaxChunk = 4096;

static void run(std::size_t chunk, const std::string& snapshot_path,
                const std::vector<std::string>& client_paths) {
    KvStore store{kMaxKeys};
    std::vector<Connection> conns = connect_all(client_paths);
    serve(conns, store, chunk);
    std::cout << "all clients disconnected, " << store.size() << " keys in store\n";

    AtomicFile snapshot = prepare_snapshot(snapshot_path, store);
    snapshot.commit();
    std::cout << "saved " << store.size() << " keys to " << snapshot_path << '\n';
}

int main(int argc, char* argv[]) {
    if (argc < 4) {
        std::cerr << "usage: kvmux CHUNK SNAPSHOT CLIENT...\n";
        return 2;
    }
    std::string_view chunk_text{argv[1]};
    std::size_t chunk = 0;
    auto [end, ec] = std::from_chars(chunk_text.data(), chunk_text.data() + chunk_text.size(), chunk);
    if (ec != std::errc{} || end != chunk_text.data() + chunk_text.size() || chunk < 1 ||
        chunk > kMaxChunk) {
        std::cerr << "kvmux: CHUNK must be a whole number from 1 to " << kMaxChunk << '\n';
        return 2;
    }
    std::vector<std::string> client_paths{argv + 3, argv + argc};

    try {
        run(chunk, argv[2], client_paths);
    } catch (const std::system_error& e) {
        std::cerr << "kvmux: " << e.what() << " (errno " << e.code().value() << ")\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "kvmux: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
