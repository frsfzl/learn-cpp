#include <iostream>

namespace units {
double c_to_f(double temperature) { return temperature * 1.8 + 32; }
double f_to_c(double temperature) { return (temperature - 32) / 1.8; }
}  // namespace units

namespace {
constexpr double kAbsoluteZeroC = -273.15;
bool is_below_absolute_zero(double temperature, char unit) {
    if (unit == 'F') {
        temperature = units::f_to_c(temperature);
    }
    return temperature < kAbsoluteZeroC;
}
}  // namespace

int main() {
    std::cout << "Enter a temperature: ";
    double temperature;
    char unit;
    if (!(std::cin >> temperature >> unit) || (unit != 'C' && unit != 'F') ||
        is_below_absolute_zero(temperature, unit)) {
        std::cerr << "bad input\n";
        return 1;
    }
    std::cout << "Converted temperature: ";
    if (unit == 'C') {
        std::cout << units::c_to_f(temperature) << "F\n";
    } else if (unit == 'F') {
        std::cout << units::f_to_c(temperature) << "C\n";
    }
}
