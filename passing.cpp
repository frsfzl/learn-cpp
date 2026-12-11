#include <iostream>

struct Player {
    char name[32];
    int score;
};

void print_player(const Player& p) {
    std::cout << "Name: " << p.name << "\n";
    std::cout << "Score: " << p.score << "\n";
}

void add_points(Player& p, int points) { p.score += points; }

int main() {
    Player faris{"Faris", 20};
    print_player(faris);
    add_points(faris, 15);
    add_points(faris, 12);
    print_player(faris);
}
