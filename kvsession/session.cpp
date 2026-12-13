// session.cpp: one client's session (Part C, TODOs 8 to 10).
// Build:
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined line_buffer.cpp store.cpp
//   session.cpp main.cpp -o kvsession

#include "session.hpp"

#include <iostream>
#include <sstream>
#include <vector>

// Provided (topic 4's split_words).
static std::vector<std::string> split_words(const std::string& line) {
    std::vector<std::string> words;
    std::istringstream in{line};
    std::string word;
    while (in >> word) {
        words.push_back(word);
    }
    return words;
}

// TODO 10: this constructor has a bug. The compiler warns about it. See the handout.
Session::Session(KvStore& store, int id)
    : id_(id), tag_("session " + std::to_string(id_)), store_(store) {
    std::cerr << tag_ << " opened\n";
}

// TODO 9: the destructor. Print the summary line to std::cerr (format in the handout).
//         Members are destroyed AFTER this body runs, so buffer_ is still usable here.
Session::~Session() {}

bool Session::receive(std::string_view bytes) {
    buffer_.append(bytes);
    std::string line;
    while (!quit_ && buffer_.next_line(line)) {
        handle_line(line);
    }
    return !quit_;
}

void Session::reply(std::string_view text) { std::cout << text << '\n'; }

void Session::reply_error(std::string_view message) {
    std::cout << "ERR " << message << '\n';
    ++errors_;
}

void Session::handle_line(const std::string& line) {
    std::vector<std::string> words = split_words(line);
    if (words.empty() || words[0][0] == '#') {
        return;
    }
    ++commands_;
    const std::string& cmd = words[0];

    // TODO 8: SET, GET, DEL, COUNT and KEYS. Spec and replies are in the handout.
    //         QUIT below shows the pattern: check the word count, then act and reply.

    if (cmd == "QUIT") {
        if (words.size() != 1) {
            reply_error("usage: QUIT");
            return;
        }
        reply("BYE");
        quit_ = true;
        return;
    }
    reply_error("unknown command '" + cmd + "'");
}

/*
Written questions (handout). Answer each in a few sentences.

Q1.

Q2.

Q3.

Q4.

Q5.

Q6.

Q7.

Q8.

TODO 14 table (paste it from the handout, then fill it in):
*/
