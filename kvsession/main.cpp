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
    // This fixed the error of the session destructor body being called after the session ended
    // message. That is because before I added the curly braces, the session object would get
    // destroyed at the end of the main function, but that would be after the last print statement.
    // introducing curly braces makes it so that the session is destroyed immediately after the
    // while loop ends.
    {
        Session session{store, 1};
        std::vector<char> chunk(chunk_size);
        // Ask for chunk_size bytes at a time. gcount() says how many the last read got.
        // The previous condition in the while loop made it so that the last few leftover bytes
        // never were processed, because the conditional stopped when the input stream was in a
        // failed state. The stream becomes in a failed state when there is less input to read than
        // the chunk size. So adding an additional check so the server only stops when all the bytes
        // have been consumed is what I did here. A short read sets failbit, so the loop skips the
        // last few bytes
        while (std::cin.read(chunk.data(), static_cast<std::streamsize>(chunk.size())) ||
               std::cin.gcount() != 0) {
            std::string_view bytes{chunk.data(), static_cast<std::size_t>(std::cin.gcount())};
            if (!session.receive(bytes)) {
                break;
            }
        }
    }
    std::cerr << "server stopped: " << store.size() << " keys\n";
    return 0;
}
