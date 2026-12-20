// commands.hpp: the key-value commands. Provided, complete. Do not change this file.
#pragma once

#include <string>
#include <string_view>

#include "store.hpp"

// What to send back to the client, and whether to disconnect it afterwards.
struct Reply {
    std::string text;
    bool close = false;
};

// Handles one command line (already trimmed, never empty) against store:
//   SET key value   -> "OK"            (value is the rest of the line; may contain spaces)
//   GET key         -> the value, or "(nil)"
//   DEL key         -> "1" if it was there, "0" if not
//   SIZE            -> the number of keys
//   QUIT            -> "BYE", and close is true
// Command names are case-insensitive. Bad input gets an "ERR ..." reply; a full store gets
// "ERR store full (max_keys N)". Nothing here throws for bad input.
Reply handle_command(KvStore& store, std::string_view line);

// s without leading and trailing spaces and tabs.
std::string_view trim(std::string_view s);
