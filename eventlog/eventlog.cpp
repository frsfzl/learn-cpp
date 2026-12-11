// eventlog.cpp: a sensor reading log (topic 4 exercise).
//
// Places you need to fill in are marked with "TODO". Read HANDOUT.md first.
// Build:
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined stats.cpp eventlog.cpp -o eventlog

#include <charconv>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "stats.h"

// One sensor: its name and every reading it has, oldest first.
struct Sensor {
    std::string name;
    std::vector<int> readings;
};

// Provided. Prints one error message to stderr, in the required format.
static void error(int line_no, std::string_view msg) {
    std::cerr << "line " << line_no << ": " << msg << '\n';
}

// Provided (this is parse_int from topic 3). Parses ALL of s as a base-10 int.
// Returns false, leaving out unchanged, if s is not exactly one int.
static bool parse_int(std::string_view s, int& out) {
    int value = 0;
    auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), value);
    if (ec != std::errc{} || end != s.data() + s.size()) {
        return false;
    }
    out = value;
    return true;
}

// TODO 6: split_words. Returns the whitespace-separated words of line, in order.
//         An empty or all-whitespace line gives an empty vector.
//         Use a std::istringstream (lesson section 8).
static std::vector<std::string> split_words([[maybe_unused]] const std::string& line) {
    return {};
}

// TODO 7: the two lookup helpers. Their types are fixed because the provided
//         COPY and CLEAR code below calls them. Compare names with ==.
//
// Returns a pointer to the sensor with this name, or nullptr if there is none.
static Sensor* find_sensor([[maybe_unused]] std::vector<Sensor>& sensors,
                           [[maybe_unused]] std::string_view name) {
    return nullptr;
}

// Returns the sensor with this name. If there is none, first adds a new sensor
// with that name and no readings at the END of sensors, then returns that one.
static Sensor& find_or_create(std::vector<Sensor>& sensors, [[maybe_unused]] std::string_view name) {
    return sensors.front();  // placeholder so this compiles; replace it
}

// Handles one command. words is never empty and words[0] is not a comment.
// Returns false when the program should stop.
static bool handle_line(std::vector<Sensor>& sensors, const std::vector<std::string>& words,
                        int line_no) {
    const std::string& cmd = words[0];

    if (cmd == "QUIT") {
        if (words.size() != 1) {
            error(line_no, "usage: QUIT");
            return true;
        }
        std::cout << "bye\n";
        return false;
    }

    // Provided, but it has a bug. See TODO 9.
    if (cmd == "COPY") {
        if (words.size() != 3) {
            error(line_no, "usage: COPY from to");
            return true;
        }
        Sensor* from = find_sensor(sensors, words[1]);
        if (from == nullptr) {
            error(line_no, "no sensor '" + words[1] + "'");
            return true;
        }
        Sensor& to = find_or_create(sensors, words[2]);
        to.readings = from->readings;
        std::cout << "OK " << to.readings.size() << '\n';
        return true;
    }

    // Provided, but it has a bug. See TODO 10.
    if (cmd == "CLEAR") {
        if (words.size() != 2) {
            error(line_no, "usage: CLEAR name");
            return true;
        }
        Sensor* found = find_sensor(sensors, words[1]);
        if (found == nullptr) {
            error(line_no, "no sensor '" + words[1] + "'");
            return true;
        }
        auto sensor = *found;
        sensor.readings.clear();
        std::cout << "OK\n";
        return true;
    }

    // TODO 8: ADD, STATS, SENSORS, DEL, DROP, HIST and CHUNK.
    //         Follow the spec and the error order in the handout exactly.

    error(line_no, "unknown command '" + cmd + "'");
    return true;
}

int main() {
    std::vector<Sensor> sensors;

    // TODO 6 (continued): read standard input one whole line at a time with std::getline.
    //   - Count lines, starting at 1, including blank and comment lines.
    //   - Split each line into words. Skip it if there are no words or the
    //     first word starts with '#'.
    //   - Otherwise pass the words to handle_line. Stop when it returns false.
    (void)handle_line;  // remove these three lines once
    (void)split_words;  // the functions are used
    (void)parse_int;

    return 0;
}
