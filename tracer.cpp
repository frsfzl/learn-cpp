#include <iostream>
#include <string>

class Tracer {
   public:
    explicit Tracer(std::string name) : name_(name) { std::cout << "construct " << name_ << '\n'; }
    ~Tracer() { std::cout << "destroy " << name_ << '\n'; }

   private:
    std::string name_;
};

int main() {
    Tracer a{"a"};
    {
        Tracer b{"b"};
        Tracer c{"c"};
        std::cout << "end of inner block\n";
    }
    Tracer d{"d"};
    std::cout << "end of main\n";
}
