// unwind.cpp: experiment (no write-up). Predict the output BEFORE you run it.
// Build:  g++ -std=c++20 -Wall -Wextra -g unwind.cpp -o unwind
// Run:    ./unwind            (the exception is caught)
//         ./unwind uncaught   (an exception nobody catches)

#include <iostream>
#include <stdexcept>
#include <string>

// Prints when it's made and when it's destroyed.
class Tracer {
public:
    explicit Tracer(const std::string& name) : name_(name) {
        std::cout << "make " << name_ << '\n';
    }
    ~Tracer() {
        std::cout << "drop " << name_ << '\n';
    }

private:
    std::string name_;
};

class Widget {
public:
    explicit Widget(bool fail) : first_("w.first"), second_("w.second") {
        std::cout << "Widget body\n";
        if (fail) {
            throw std::runtime_error("widget failed");
        }
    }
    ~Widget() {
        std::cout << "~Widget\n";
    }

private:
    Tracer first_;
    Tracer second_;
};

static void inner() {
    Tracer a{"inner.a"};
    Widget w{true};
    Tracer b{"inner.b"};
    std::cout << "inner end\n";
}

static void middle() {
    Tracer m{"middle.m"};
    try {
        inner();
    } catch (const std::logic_error& e) {
        std::cout << "middle caught: " << e.what() << '\n';
    }
    std::cout << "middle after try\n";
}

int main(int argc, char*[]) {
    Tracer t{"main.t"};
    if (argc > 1) {
        middle();  // no try around this one
    }
    try {
        middle();
    } catch (const std::exception& e) {
        std::cout << "main caught: " << e.what() << '\n';
    }
    std::cout << "main done\n";
}
