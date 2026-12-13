// session.h: one client's conversation with the server.
// Provided. Do not change this file, except for the fix in TODO 10.
#pragma once

#include <string>
#include <string_view>

#include "line_buffer.hpp"
#include "store.hpp"

class Session {
   public:
    // Starts a session for client number id, using store for every command.
    // The store is NOT owned by the session: it must outlive the session.
    // Prints "session ID opened" to std::cerr.
    Session(KvStore& store, int id);

    // Prints the summary line to std::cerr (see the handout). TODO 9.
    ~Session();

    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    // Call this with each chunk of bytes received from the client, in order.
    // Appends them to the buffer, then handles every complete line in it, until the
    // buffer has no complete line left or the client sent QUIT.
    // Returns false once QUIT has been handled: the caller must stop reading and must
    // not call receive again. Otherwise returns true.
    bool receive(std::string_view bytes);

   private:
    void handle_line(const std::string& line);   // TODO 8
    void reply(std::string_view text);           // writes text and '\n' to std::cout
    void reply_error(std::string_view message);  // replies "ERR message" and counts an error

    std::string tag_;  // "session ID", used at the start of every log line
    int id_;
    KvStore& store_;  // a reference member: the session uses the store, never owns it
    LineBuffer buffer_;
    int commands_ = 0;   // lines handled (not counting blank lines and comments)
    int errors_ = 0;     // ERR replies sent
    bool quit_ = false;  // true once QUIT has been handled
};
