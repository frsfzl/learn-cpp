// tracer.cpp: the experiment from lesson section 15. Provided.
//
// Tracer prints a line from every special member function, so you can SEE every copy and
// every move. Before you run it, write down what you expect each numbered part to print
// (just the words: construct, COPY, move, ...). Then run it and compare. Written question 1
// asks about the parts that surprised you.
//
// Build and run:
//   g++ -std=c++20 -Wall -Wextra -g tracer.cpp -o tracer && ./tracer

#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

class Tracer {
public:
    explicit Tracer(std::string name) : name_(std::move(name)) { log("construct"); }
    Tracer(const Tracer& other) : name_(other.name_) { log("COPY"); }
    Tracer(Tracer&& other) noexcept : name_(std::move(other.name_)) {
        other.name_ = "(moved-from)";
        log("move");
    }
    Tracer& operator=(const Tracer& other) {
        name_ = other.name_;
        log("COPY assign");
        return *this;
    }
    Tracer& operator=(Tracer&& other) noexcept {
        name_ = std::move(other.name_);
        other.name_ = "(moved-from)";
        log("move assign");
        return *this;
    }
    ~Tracer() { log("destroy"); }

    const std::string& name() const { return name_; }

private:
    void log(const char* what) const { std::cout << "  " << what << ' ' << name_ << '\n'; }
    std::string name_;
};

// Like Tracer, but the move constructor is NOT noexcept. (No assignments or destructor
// logging, to keep part 10's output short.)
class Risky {
public:
    explicit Risky(std::string name) : name_(std::move(name)) { log("construct"); }
    Risky(const Risky& other) : name_(other.name_) { log("COPY"); }
    Risky(Risky&& other) : name_(std::move(other.name_)) { log("move"); }  // no noexcept

private:
    void log(const char* what) const { std::cout << "  " << what << ' ' << name_ << '\n'; }
    std::string name_;
};

static Tracer make(const std::string& name) {
    return Tracer{name};  // returns a temporary (a prvalue)
}

static Tracer make_named(const std::string& name) {
    Tracer t{name};
    return t;  // returns a named local
}

static Tracer pick(bool first) {
    Tracer a{"pick-a"};
    Tracer b{"pick-b"};
    if (first) {
        return a;
    }
    return b;
}

static void keep(Tracer t) {  // takes its parameter BY VALUE
    std::cout << "  keep() got " << t.name() << '\n';
}

static void part(const char* title) { std::cout << "\n--- " << title << '\n'; }

int main() {
    part("1: Tracer a{\"a\"};  Tracer b = a;");
    Tracer a{"a"};
    Tracer b = a;

    part("2: Tracer c = std::move(a);  then print a.name()");
    Tracer c = std::move(a);
    std::cout << "  a.name() is now: " << a.name() << '\n';

    part("3: Tracer d = make(\"d\");");
    Tracer d = make("d");

    part("4: Tracer e = make_named(\"e\");");
    Tracer e = make_named("e");

    part("5: Tracer f = pick(true);");
    Tracer f = pick(true);

    part("6: const Tracer g{\"g\"};  Tracer h = std::move(g);");
    const Tracer g{"g"};
    Tracer h = std::move(g);

    part("7: b = c;  then  b = std::move(d);");
    b = c;
    b = std::move(d);

    part("8: keep(c);  then  keep(std::move(c));");
    keep(c);
    keep(std::move(c));

    part("9: std::vector<Tracer>, push_back three times, no reserve");
    {
        std::vector<Tracer> v;
        v.push_back(Tracer{"v1"});
        v.push_back(Tracer{"v2"});
        v.push_back(Tracer{"v3"});
        part("9b: end of scope");
    }

    part("10: the same with Risky (move constructor not noexcept)");
    {
        std::vector<Risky> v;
        v.push_back(Risky{"r1"});
        v.push_back(Risky{"r2"});
        v.push_back(Risky{"r3"});
        part("10b: end of scope");
    }

    part("11: push_back(Tracer{\"p\"}) vs emplace_back(\"q\")");
    {
        std::vector<Tracer> v;
        v.reserve(2);
        v.push_back(Tracer{"p"});
        v.emplace_back("q");
        part("11b: end of scope");
    }

    part("12: slicing. Copy and move a runtime_error into a plain std::exception");
    {
        std::runtime_error err{"disk on fire"};
        std::exception copied = err;
        std::exception moved = std::move(err);
        std::cout << "  err.what():    " << err.what() << '\n';
        std::cout << "  copied.what(): " << copied.what() << '\n';
        std::cout << "  moved.what():  " << moved.what() << '\n';
        const std::exception& ref = std::runtime_error{"still on fire"};
        std::cout << "  ref.what():    " << ref.what() << '\n';
    }

    part("end of main: everything left is destroyed, in reverse order of construction");
}
