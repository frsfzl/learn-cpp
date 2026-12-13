// main.cpp: reads standard input in chunks and feeds them to one Session.
// Provided, but it has two bugs: TODO 11 and TODO 12 in the handout.
//
// Usage: ./kvsession [chunk_size]     (default 4096)
// The chunk size is how many bytes each read asks for. It stands in for the way recv()
// on a socket hands you whatever bytes have arrived: maybe half a line, maybe many lines.
// The output must be the same for every chunk size.
//
// Build:
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined line_buffer.cpp store.cpp
//   session.cpp main.cpp -o kvsession

#include <charconv>
#include <cstddef>
#include <iostream>
#include <string_view>
#include <system_error>
#include <vector>

#include "session.hpp"
#include "store.hpp"

// Small on purpose, so the tests can fill the store.
constexpr std::size_t kMaxKeys = 5;

int main(int argc, char* argv[]) {
    std::size_t chunk_size = 4096;
    if (argc == 2) {
        std::string_view arg{argv[1]};
        auto [end, ec] = std::from_chars(arg.data(), arg.data() + arg.size(), chunk_size);
        if (ec != std::errc{} || end != arg.data() + arg.size() || chunk_size == 0) {
            std::cerr << "usage: kvsession [chunk_size >= 1]\n";
            return 1;
        }
    } else if (argc > 2) {
        std::cerr << "usage: kvsession [chunk_size >= 1]\n";
        return 1;
    }

    KvStore store{kMaxKeys};
    Session session{store, 1};
    std::vector<char> chunk(chunk_size);
    // Ask for chunk_size bytes at a time. gcount() says how many the last read got.
    while (std::cin.read(chunk.data(), static_cast<std::streamsize>(chunk.size()))) {
        std::string_view bytes{chunk.data(), static_cast<std::size_t>(std::cin.gcount())};
        if (!session.receive(bytes)) {
            break;
        }
    }
    std::cerr << "server stopped: " << store.size() << " keys\n";
    return 0;
}
