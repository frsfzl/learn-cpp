#include <iostream>

void swap_ints(int& a, int& b) {
    int temp = a;
    a = b;
    b = temp;
}

int main() {
    int a = 1;
    int b = 2;
    std::cout << "a: " << a << "\nb: " << b << "\n";
    swap_ints(a, b);
    std::cout << "a: " << a << "\nb: " << b << "\n";

    int x = 1, y = 2;
    int& r = x;
    r = y;
    r = 7;
    std::cout << "x: " << x << "\ny: " << y << "\n";
}
