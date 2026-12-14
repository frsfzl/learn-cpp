// session.cpp: one client's session (Part C, TODOs 8 to 10).
// Build:
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined line_buffer.cpp store.cpp
//   session.cpp main.cpp -o kvsession

#include "session.hpp"

#include <iostream>
#include <sstream>
#include <vector>

#include "conversions.hpp"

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
// The bug was that since members are initialized the way they are declared in the class, tag_ is
// declared first, so when tag is declared id is still undeclared, so passing in id to the tag
// iniitalizer is a mistake. The fix is to pass in the id paramter, and also in order to get rid of
// the warnings i swapped the id and tag variables.
Session::Session(KvStore& store, int id)
    : tag_("session " + std::to_string(id)), id_(id), store_(store) {
    std::cerr << tag_ << " opened\n";
}

// TODO 9: the destructor. Print the summary line to std::cerr (format in the handout).
//         Members are destroyed AFTER this body runs, so buffer_ is still usable here.
Session::~Session() {
    std::cerr << tag_ << " closed: " << commands_ << " commands, " << errors_ << " errors"
              << (!quit_ ? (", no QUIT, " + std::to_string(buffer_.size()) + " bytes unprocessed\n")
                         : "\n");
}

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
    if (cmd == "SET") {
        if (words.size() != 3) {
            reply_error("usage: SET key value");
            return;
        }
        if (!store_.set(words[1], words[2])) {
            reply_error("store full");
            return;
        }

        reply("OK");
        return;
    }

    if (cmd == "GET") {
        if (words.size() != 2) {
            reply_error("usage: GET key");
            return;
        }

        const std::string* value = store_.get(words[1]);

        if (!value) {
            reply("NOT_FOUND");
            return;
        }

        reply("VALUE " + *value);
        return;
    }

    if (cmd == "DEL") {
        if (words.size() != 2) {
            reply_error("usage: DEL key");
            return;
        }

        if (!store_.del(words[1])) {
            reply("NOT_FOUND");
            return;
        }

        reply("DELETED");
        return;
    }

    if (cmd == "COUNT") {
        if (words.size() != 1) {
            reply_error("usage: COUNT");
            return;
        }
        reply("COUNT " + std::to_string(store_.size()));
        return;
    }

    if (cmd == "KEYS") {
        if (words.size() != 1) {
            reply_error("usage: KEYS");
            return;
        }

        std::string out = "KEYS";
        std::vector<std::string> keys = store_.keys();

        for (const auto& key : keys) {
            out += " ";
            out += key;
        }
        reply(out);

        return;
    }
    reply_error("unknown command '" + cmd + "'");
}

/*
Written questions (handout). Answer each in a few sentences.

Q1. The bytes that are read are actually the total amount of bytes in the chunk. however the failbit
flag was on, and gcount returns the total number of bytes read in that specific read. The original
while condition skpped those bytes because the condition become false as soon as the failbit was
turned on when the whole chunk was smaller than the chunk size so the last read didn't happen and
was skipped. If the chunk size is a multiiple of chunk_size there wouldn't be left over bits, so 1
always works and 7 happened to work.

Q2. The Session's _tag gets destroyed first then the actual Session, and then the Store. My code
made it so the Session and it's members get destroyed before I print that last statement. Because
the session takes a reference to the store., and it would be a dangling pointer if the destructor
used store_ and store had already been destroyed.

Q3. tag_ contained a garbage value because id_ was unitialized at that time. Moving it did not
matter because members are initialized based on the order they are declared in the class. I chose
the one where i made tag_ take in the paramter. This is more robust because it guarantees that tag
gets a proper value passed into it.

Q4. (a) std::size_t because that is the variable .size() returns. If it is an int we would get a
warning about comparing types that have different signedness. (b) because get is a const member
function so it can't edit the actual object, therefore it is not allowed to return a string pointer
that can be edited (c) 42

Q5. the KvStore object owns itself and lives on the stack, the array of Entry elements is on the
heap and owned by the store. The actual characters are on the heap outside of the actual Entry, but
owned by the Entry. The Session object is on the stack and owns itself, the bytes in the LineBuffer
are on the heap and owned by the LineBuffer. The destructor of the owner frees each heap block.

Q6. It is not safe because setting may cause the store to exceed capacity and reallocate itself at a
different address, meaning v is a danglign pointer. No, it would not because a string_view is also
essentialy just a pointer with a length.

Q7. skipped

Q8. The equals operator does copy-initializing, so it does an implicit conversion of view into s.
Since, std::string however is marked explicit, copy-initializing is not allowed. However the curly
braces do direct-initializing, so you must name the type when converting, which is allowed in the
standard library. The library authors did this because convertina a view into a string does real
work like allocating memory, whcih they need to make sure people are being intentional about. (b)
That compiles because Endpoint isn't an explicit constructor, so copy-initializing is allowed. It is
not correct code because the view points at a temporary which will disappear at the end of the line.
v2 points at garbage after the line.

TODO 14 table (paste it from the handout, then fill it in):
1. predicted: error
2. error
3. compiles
4. error compiles - this does compile because add takes two fractions, and the 3 could convert into
a Fraction, and the method would be good.
5. compiles
6. compiles
7. error
8. error
9. error
10. compiles
11. compiles
*/
