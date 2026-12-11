#include <iostream>

int main() {
    std::cout << "How many numbers will you enter? ";
    int count;
    if (!(std::cin >> count)) {
        std::cerr << "bad input\n";
        return 1;
    }
    if (count <= 0) {
        std::cerr << "bad input\n";
        return 1;
    }

    std::cout << "1: ";
    double number;
    if (!(std::cin >> number)) {
        std::cerr << "bad input\n";
        return 1;
    }
    double min = number;
    double max = number;
    double sum = number;

    for (int i = 1; i < count; i++) {
        std::cout << i + 1 << ": ";
        if (!(std::cin >> number)) {
            std::cerr << "bad input\n";
            return 1;
        }
        sum += number;
        if (number < min) {
            min = number;
        } else if (number > max) {
            max = number;
        }
    }

    double average = sum / count;
    std::cout << "Average: " << average << " Minimum: " << min << " Maximum: " << max << "\n";
}
