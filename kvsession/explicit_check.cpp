// explicit_check.cpp: short lines that compile or not depending on your TODO 13 choices.
// Provided. Do not change this file.
//
// Compile ONE case at a time with -DCASE=n and see whether it compiles. Before you run
// anything, write your predictions in the table in the handout (TODO 14).
//   g++ -std=c++20 -fsyntax-only -DCASE=1 explicit_check.cpp
// The handout has a loop that runs all of them.

#include <string>
#include <string_view>

#include "conversions.hpp"
#include "line_buffer.hpp"
#include "store.hpp"

static int report(const KvStore& store) { return static_cast<int>(store.size()); }

static Endpoint make_local(Port port) {
#if CASE == 6
    return {"localhost", port};
#else
    return Endpoint{"localhost", port};
#endif
}

int main() {
    Fraction half{1, 2};
    std::string_view view = "hello";
    (void)half;
    (void)view;
    (void)make_local;
    (void)report;

#if CASE == 1
    Port p = 8080;
    (void)p;
#elif CASE == 2
    listen_on(16, 8080);  // arguments in the wrong order
#elif CASE == 3
    set_timeout(30);
#elif CASE == 4
    print(add(half, 3));
#elif CASE == 5
    Fraction f = 2;
    (void)f;
#elif CASE == 6
    // (the case 6 code is in make_local above)
#elif CASE == 7
    LineBuffer b = 64;
    (void)b;
#elif CASE == 8
    report(10);
#elif CASE == 9
    std::string s = view;
    (void)s;
#elif CASE == 10
    std::string s{view};
    (void)s;
#elif CASE == 11
    std::string_view v2 = std::string{"temp"};
    (void)v2;
#endif
    return 0;
}
