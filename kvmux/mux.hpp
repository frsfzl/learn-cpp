// mux.hpp: kvmux's connection handling. Provided. Do not change this file.
// mux.cpp has TODOs 8 to 12.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "atomic_file.hpp"
#include "connection.hpp"
#include "store.hpp"

// The client's name: the file name without its folder and without a ".txt" ending.
// "alice.txt" -> "alice", "clients/bob.txt" -> "bob", "carol" -> "carol".
std::string client_name(std::string_view path);

// Opens the client file at path for reading and returns its Connection.
// Throws std::system_error ("PATH: reason") if it can't be opened.
Connection open_connection(const std::string& path);

// Opens every client file, in order, printing "connected NAME (open fds: N)" after each.
// If one can't be opened, the std::system_error goes to the caller, and every client opened
// so far must be closed again (by their destructors, not by you).
std::vector<Connection> connect_all(const std::vector<std::string>& paths);

// Removes conns[i], keeping the others in the same order, and then prints
// "disconnected NAME (commands: N, open fds: K)". K is counted AFTER the client's
// descriptor has been closed.
void disconnect(std::vector<Connection>& conns, std::size_t i);

// Serves clients round-robin until all have disconnected. See the handout for the rules.
void serve(std::vector<Connection>& conns, KvStore& store, std::size_t chunk);

// Writes every entry of store as a "key value" line to a new AtomicFile for path, and
// returns that file NOT committed: the caller decides whether to commit it.
AtomicFile prepare_snapshot(const std::string& path, const KvStore& store);
