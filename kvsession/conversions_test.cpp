// conversions_test.cpp: uses the Part D types the way they are meant to be used.
// Provided. Do not change this file. It must compile with zero warnings whatever you
// decide in TODO 13, because it always spells out the type it wants.
// Build (it needs line_buffer.cpp and store.cpp for the last two lines):
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined line_buffer.cpp store.cpp
//   conversions_test.cpp -o conversions_test

#include "conversions.hpp"

#include "line_buffer.hpp"
#include "store.hpp"

int main() {
    Port http{80};
    std::cout << "http is port " << http.number() << '\n';
    listen_on(Port{8080}, 16);

    set_timeout(Seconds{30});

    Fraction half{1, 2};
    Fraction three{3};
    print(add(half, three));

    Endpoint local{"localhost", Port{6379}};
    connect_to(local);
    connect_to(Endpoint{"example.com", Port{443}});

    LineBuffer buffer{64};
    std::cout << "buffer capacity " << buffer.capacity() << '\n';

    KvStore store{10};
    std::cout << "store max_keys " << store.max_keys() << '\n';
    return 0;
}
