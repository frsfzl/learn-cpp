// eventlog.cpp: a sensor reading log (topic 4 exercise).
//
// Places you need to fill in are marked with "TODO". Read HANDOUT.md first.
// Build:
//   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined stats.cpp eventlog.cpp -o eventlog

#include <endian.h>
#include <pthread.h>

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
static std::vector<std::string> split_words(const std::string& line) {
    std::vector<std::string> words{};
    std::istringstream in{line};
    std::string word;
    while (in >> word) {
        words.push_back(word);
    }
    return words;
}

// TODO 7: the two lookup helpers. Their types are fixed because the provided
//         COPY and CLEAR code below calls them. Compare names with ==.
//
// Returns a pointer to the sensor with this name, or nullptr if there is none.
static Sensor* find_sensor(std::vector<Sensor>& sensors, std::string_view name) {
    for (auto& sensor : sensors) {
        if (sensor.name == name) return &sensor;
    }
    return nullptr;
}

// Returns the sensor with this name. If there is none, first adds a new sensor
// with that name and no readings at the END of sensors, then returns that one.
static Sensor& find_or_create(std::vector<Sensor>& sensors, std::string_view name) {
    Sensor* sensor = find_sensor(sensors, name);
    if (sensor) {
        return *sensor;
    }
    sensors.push_back(Sensor{std::string{name}, {}});
    return sensors.back();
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
    // The bug here is that when to was created, the sensors vector exceeded the capacity, so it was
    // reallocated elsewhere. This means the from pointer is dangling. The fix is to make a copy of
    // the readings from the from sensor and copy that into the to sensor. This one in particular
    // failed because usually the third item triggers a reallocation.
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
        std::vector<int> copy = from->readings;
        Sensor& to = find_or_create(sensors, words[2]);
        to.readings = copy;
        std::cout << "OK " << to.readings.size() << '\n';
        return true;
    }

    // Provided, but it has a bug. See TODO 10.
    // The sensor variable was a copy, so changing it didn't change the actual sensor. Making it a
    // reference fixed the issue.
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
        auto& sensor = *found;
        sensor.readings.clear();
        std::cout << "OK\n";
        return true;
    }

    // TODO 8: ADD, STATS, SENSORS, DEL, DROP, HIST and CHUNK.
    //         Follow the spec and the error order in the handout exactly.
    if (cmd == "ADD") {
        if (words.size() < 3) {
            error(line_no, "usage: ADD name value...");
            return true;
        }
        std::vector<int> valid;
        for (std::size_t i = 2; i < words.size(); ++i) {
            int value;
            bool converted = parse_int(words[i], value);
            if (!converted) {
                error(line_no, "'" + words[i] + "' is not an integer");
                return true;
            }
            valid.push_back(value);
        }
        Sensor& s = find_or_create(sensors, words[1]);
        s.readings.insert(s.readings.end(), valid.begin(), valid.end());
        std::cout << "OK " << s.readings.size() << "\n";
        return true;
    }

    if (cmd == "STATS") {
        if (words.size() != 2) {
            error(line_no, "usage: STATS name");
            return true;
        }
        Sensor* s = find_sensor(sensors, words[1]);
        if (!s) {
            error(line_no, "no sensor '" + words[1] + "'");
            return true;
        }
        if (s->readings.empty()) {
            std::cout << words[1] << ": no readings\n";
            return true;
        }
        int lo;
        int hi;
        min_max(s->readings, lo, hi);
        int total = sum(s->readings);
        double mean = (double)total / s->readings.size();
        std::cout << words[1] << ": count=" << s->readings.size() << " sum=" << total
                  << " min=" << lo << " max=" << hi << " mean=" << std::fixed
                  << std::setprecision(2) << mean << "\n";
        return true;
    }

    if (cmd == "SENSORS") {
        if (words.size() != 1) {
            error(line_no, "usage: SENSORS");
            return true;
        }
        for (const auto& s : sensors) {
            std::cout << s.name << " (" << s.readings.size() << " readings)\n";
        }
        std::cout << "(" << sensors.size() << " sensors)\n";
        return true;
    }

    if (cmd == "DEL") {
        if (words.size() != 2) {
            error(line_no, "usage: DEL name");
            return true;
        }
        Sensor* s = find_sensor(sensors, words[1]);
        if (!s) {
            error(line_no, "no sensor '" + words[1] + "'");
            return true;
        }
        sensors.erase(sensors.begin() + (s - sensors.data()));
        std::cout << "OK\n";
        return true;
    }

    if (cmd == "DROP") {
        if (words.size() != 3) {
            error(line_no, "usage: DROP name threshold");
            return true;
        }

        int threshold;
        bool converted = parse_int(words[2], threshold);
        if (!converted) {
            error(line_no, "'" + words[2] + "' is not an integer");
            return true;
        }

        Sensor* s = find_sensor(sensors, words[1]);
        if (!s) {
            error(line_no, "no sensor '" + words[1] + "'");
            return true;
        }

        std::size_t dropped = remove_below(s->readings, threshold);
        std::cout << "dropped " << dropped << "\n";
        return true;
    }

    if (cmd == "HIST") {
        if (words.size() != 4) {
            error(line_no, "usage: HIST name lo width");
            return true;
        }

        int lo;
        bool converted = parse_int(words[2], lo);
        if (!converted) {
            error(line_no, "'" + words[2] + "' is not an integer");
            return true;
        }

        int width;
        bool converted2 = parse_int(words[3], width);
        if (!converted2) {
            error(line_no, "'" + words[3] + "' is not an integer");
            return true;
        }
        if (width <= 0) {
            error(line_no, "width must be positive");
            return true;
        }

        Sensor* s = find_sensor(sensors, words[1]);
        if (!s) {
            error(line_no, "no sensor '" + words[1] + "'");
            return true;
        }

        std::array<int, kBuckets> hist = histogram(s->readings, lo, width);
        for (int count : hist) {
            std::cout << "[" << lo << "," << lo + width << "): " << count << "\n";
            lo += width;
        }

        std::cout << "outside: " << (s->readings.size() - sum(hist)) << "\n";
        return true;
    }

    if (cmd == "CHUNK") {
        if (words.size() != 3) {
            error(line_no, "usage: CHUNK name size");
            return true;
        }

        int size;
        bool converted = parse_int(words[2], size);
        if (!converted) {
            error(line_no, "'" + words[2] + "' is not an integer");
            return true;
        }
        if (size <= 0) {
            error(line_no, "size must be positive");
            return true;
        }

        Sensor* s = find_sensor(sensors, words[1]);
        if (!s) {
            error(line_no, "no sensor '" + words[1] + "'");
            return true;
        }

        std::vector<std::vector<int>> chunks = chunk(s->readings, size);
        for (const auto& row : chunks) {
            for (int value : row) {
                std::cout << value << " ";
            }
            std::cout << "(sum " << sum(row) << ")\n";
        }
        std::cout << "(" << chunks.size() << " chunks)\n";
        return true;
    }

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
    std::string line;
    int line_no = 0;
    while (std::getline(std::cin, line)) {
        ++line_no;
        std::vector<std::string> words = split_words(line);
        if (words.empty() || words.front().starts_with('#')) continue;
        if (!handle_line(sensors, words, line_no)) {
            break;
        }
    }

    return 0;
}
