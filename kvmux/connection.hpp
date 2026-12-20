// connection.hpp: everything kvmux knows about one client. Provided. Do not change this file.
//
// This is the struct your server will keep one of per connected client, in a
// std::vector<Connection>. Look at what it does NOT have: no destructor, no copy or move
// functions. It doesn't need any. Every member already knows how to clean itself up and how
// to move itself, so the compiler-written versions do the right thing (rule of zero).
// Fd can't be copied, so neither can Connection. Fd and LineBuffer can be moved, so
// Connection can be moved, and that's exactly what std::vector needs.
#pragma once

#include <string>

#include "fd.hpp"
#include "line_buffer.hpp"

struct Connection {
    std::string name;  // "alice" for the client file alice.txt
    Fd fd;             // the client's input
    LineBuffer in;     // bytes received but not yet handled as a line
    int commands = 0;  // lines handled for this client (blank lines don't count)
};
