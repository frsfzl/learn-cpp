// mux.cpp: kvmux's connection handling. TODOs 8 to 12.
// 8, 9 and 10 are planted bugs in code that is otherwise finished. 11 and 12 are yours.

#include "mux.hpp"

#include <iostream>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "commands.hpp"

std::string client_name(std::string_view path) {
    std::size_t slash = path.rfind('/');
    if (slash != std::string_view::npos) {
        path.remove_prefix(slash + 1);
    }
    if (path.ends_with(".txt")) {
        path.remove_suffix(4);
    }
    return std::string{path};
}

static void print_connected(const Connection& c) {
    std::cout << "connected " << c.name << " (open fds: " << Fd::open_count() << ")\n";
}

// TODO 8: planted bug. This doesn't compile. Read the whole error message, starting at the
// first "error:" line, then fix it without removing std::move.
Connection open_connection(const std::string& path) {
    const Fd fd = Fd::open_read(path);  // const unless there's a reason not to
    Connection conn{client_name(path), std::move(fd), LineBuffer{}};
    return conn;
}

// TODO 9: planted bug. Compiles, runs, no sanitizer error, wrong output.
std::vector<Connection> connect_all(const std::vector<std::string>& paths) {
    std::vector<Connection> conns;
    for (const std::string& path : paths) {
        Connection conn = open_connection(path);
        conns.push_back(std::move(conn));
        print_connected(conn);
    }
    return conns;
}

// TODO 11: yours. Remove conns[i] WITHOUT vector::erase: move every later element one place
// down, then pop_back. Then print the line described in mux.hpp. Think about which
// information you need to save first, and why.
void disconnect([[maybe_unused]] std::vector<Connection>& conns, [[maybe_unused]] std::size_t i) {
    throw std::logic_error("TODO 11: disconnect() not written yet");
}

static void say(const Connection& c, std::string_view text) {
    std::cout << '[' << c.name << "] " << text << '\n';
}

// TODO 10: planted bug. Fine on most scenarios. ASan stops 06-join with
// "heap-use-after-free". Fix it so that the output stays exactly as the handout describes.
void serve(std::vector<Connection>& conns, KvStore& store, std::size_t chunk) {
    while (!conns.empty()) {
        std::size_t i = 0;
        while (i < conns.size()) {
            Connection& c = conns[i];
            bool close = false;
            std::string bytes = c.fd.read_some(chunk);
            if (bytes.empty()) {
                if (c.in.pending() > 0) {
                    say(c, "dropped " + std::to_string(c.in.pending()) +
                               " bytes of unterminated input");
                }
                close = true;
            } else {
                c.in.feed(bytes);
                while (auto line = c.in.next_line()) {
                    std::string_view text = trim(*line);
                    if (text.empty()) {
                        continue;
                    }
                    ++c.commands;
                    if (text.starts_with("JOIN ")) {
                        std::string path{trim(text.substr(5))};
                        try {
                            Connection joined = open_connection(path);
                            conns.push_back(std::move(joined));
                            print_connected(conns.back());
                            say(c, "OK");
                        } catch (const std::system_error& e) {
                            say(c, std::string{"ERR "} + e.what());
                        }
                        continue;
                    }
                    Reply reply = handle_command(store, text);
                    say(c, reply.text);
                    if (reply.close) {
                        close = true;
                        break;
                    }
                }
                if (!close && c.in.overlong()) {
                    say(c, "ERR line too long");
                    close = true;
                }
            }
            if (close) {
                disconnect(conns, i);  // the next client is now at index i
            } else {
                ++i;
            }
        }
    }
}

// TODO 12: yours. Create the AtomicFile as a named local, write the entries, return it.
// This only compiles once TODO 5 has made AtomicFile movable. Why? (Lesson section 12.)
AtomicFile prepare_snapshot([[maybe_unused]] const std::string& path,
                            [[maybe_unused]] const KvStore& store) {
    throw std::logic_error("TODO 12: prepare_snapshot() not written yet");
}
