// cin_fail.cpp: written question 3. Your old weak spot, now with exceptions.
// Build:  g++ -std=c++20 -Wall -Wextra -g cin_fail.cpp -o cin_fail
// Run each of these, but write down your prediction for all four first:
//   printf '1 2 x 4\n' | ./cin_fail
//   printf '1 2 3\n'   | ./cin_fail
//   printf '1 2 x 4\n' | ./cin_fail throw
//   printf '1 2 3\n'   | ./cin_fail throw

#include <iostream>
#include <string>
#include <string_view>

int main(int argc, char* argv[]) {
    bool use_exceptions = argc > 1 && std::string_view{argv[1]} == "throw";
    if (use_exceptions) {
        // From now on, any time cin's failbit gets set, cin throws std::ios_base::failure.
        std::cin.exceptions(std::ios::failbit);
    }

    int sum = 0;
    int n = -1;
    try {
        while (std::cin >> n) {
            sum += n;
        }
    } catch (const std::ios_base::failure&) {
        std::cout << "caught std::ios_base::failure\n";
    }
    std::cout << "sum " << sum << ", n " << n << ", fail " << std::cin.fail() << ", eof "
              << std::cin.eof() << '\n';

    std::cin.exceptions(std::ios::goodbit);  // switch exceptions off again
    std::cin.clear();
    std::string word;
    if (std::cin >> word) {
        std::cout << "next word: " << word << '\n';
    } else {
        std::cout << "no next word\n";
    }
}
