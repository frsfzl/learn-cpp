#include <iostream>

int main() {
    int n;
    if (!(std::cin >> n)) {
        std::cerr << "bad input\n";
        return 1;
    }

    auto sum = 0.0;
    for (int i = 1; i <= n; i++) {
        sum += 1.0 / i;
    }

    std::cout << sum << "\n";
}
