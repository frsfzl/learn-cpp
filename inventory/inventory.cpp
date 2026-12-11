// inventory.cpp: Topic 2 exercise (references, pointers, const, auto)
//
// Places you need to fill in are marked with "TODO". Read the handout first.
// Build:  g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined inventory.cpp -o inventory

#include <cstring>
#include <iomanip>
#include <iostream>
#include <limits>

constexpr int kMaxItems = 50;
constexpr int kNameLen = 20;  // room for 19 characters plus '\0'

struct Item {
    char name[kNameLen];
    int qty;
    double price;

    double value() const { return qty * price; }
};

// Provided. Reads one item ("name qty price") from std::cin into item.
// Returns false if the input could not be read.
// std::setw(kNameLen) stops >> from writing past the end of the name array.
bool read_item(Item& item) {
    std::cin >> std::setw(kNameLen) >> item.name >> item.qty >> item.price;
    return !std::cin.fail();
}

// Provided. Throws away the rest of the current input line.
void skip_line() { std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n'); }

//         auto originally was of type Item and was a completely new copy. It is now a type
//         Item & so it's just another name for that specific item and can edit it.
void apply_discount(Item* items, int count, double percent) {
    for (int i = 0; i < count; ++i) {
        auto& item = items[i];
        item.price = item.price * (1.0 - percent / 100.0);
    }
}

// I chose the following paramter because passing by reference for this struct is more efficient and
// it's const becuase I won't edit it
void print_item(const Item& item) {
    std::cout << item.name << ": " << item.qty << " @ $" << item.price << " = $" << item.value()
              << "\n";
}

// I chose constant here because I wont edit the array, and we are returning an Item pointer because
// there is a chance we might return nothing
Item* find_item(Item items[], int count, const char* name) {
    for (int i = 0; i < count; i++) {
        if (std::strcmp(items[i].name, name) == 0) {
            return &items[i];
        }
    }
    return nullptr;
}

const Item* find_cheapest(const Item items[], int count) {
    const Item* cheapest = &items[0];
    for (int i = 1; i < count; i++) {
        if (items[i].price < cheapest->price) {
            cheapest = &items[i];
        }
    }
    return cheapest;
}

double inventory_value(const Item items[], int count) {
    double total = 0;
    for (int i = 0; i < count; i++) {
        total += items[i].value();
    }
    return total;
}

void restock(Item& item, int amount) { item.qty += amount; }

bool sell(Item& item, int amount) {
    if (amount > item.qty) {
        return false;
    }
    item.qty -= amount;
    return true;
}

Item* read_arguments(Item items[], int count, int& amount) {
    char name[kNameLen];

    if (!(std::cin >> name >> amount)) {
        std::cerr << "Error: expected a number\n";
        std::cin.clear();
        skip_line();
        return nullptr;
    } else if (amount <= 0) {
        std::cerr << "Error: amount must be positive\n";
        return nullptr;
    }

    Item* item = find_item(items, count, name);
    if (!item) {
        std::cerr << "Error: no item named " << name << "\n";
        return nullptr;
    }
    return item;
}

int main() {
    std::cout << std::fixed << std::setprecision(2);  // print doubles with 2 decimals

    int count = 0;
    if (!(std::cin >> count) || count < 1 || count > kMaxItems) {
        std::cerr << "Error: bad item count\n";
        return 1;
    }

    Item items[kMaxItems]{};
    for (int i = 0; i < count; ++i) {
        if (!read_item(items[i])) {
            std::cerr << "Error: bad item on line " << i + 2 << "\n";
            return 1;
        }
    }

    char cmd[16];
    while (std::cin >> std::setw(sizeof cmd) >> cmd) {
        if (std::strcmp(cmd, "quit") == 0) {
            break;
        } else if (std::strcmp(cmd, "list") == 0) {
            for (int i = 0; i < count; i++) {
                const auto& item = items[i];
                print_item(item);
            }
        } else if (std::strcmp(cmd, "value") == 0) {
            double value = inventory_value(items, count);
            std::cout << "Total value: $" << value << "\n";
        } else if (std::strcmp(cmd, "cheapest") == 0) {
            const Item* item = find_cheapest(items, count);
            std::cout << "Cheapest: " << item->name << " at $" << item->price << "\n";
        } else if (std::strcmp(cmd, "restock") == 0) {
            int amount = 0;
            Item* it = read_arguments(items, count, amount);
            if (it) {
                restock(*it, amount);
                std::cout << "Restocked " << it->name << ", now " << it->qty << " in stock\n";
            }
        } else if (std::strcmp(cmd, "sell") == 0) {
            int amount = 0;
            Item* it = read_arguments(items, count, amount);
            if (it) {
                bool sold = sell(*it, amount);
                if (!sold) {
                    std::cerr << "Error: only " << it->qty << " " << it->name << " in stock\n";
                } else {
                    std::cout << "Sold " << amount << " " << it->name << ", now " << it->qty
                              << " in stock\n";
                }
            }

        } else if (std::strcmp(cmd, "discount") == 0) {
            double percent;
            if (!(std::cin >> percent)) {
                std::cerr << "Error: expected a number\n";
                std::cin.clear();
                skip_line();
            } else {
                apply_discount(items, count, percent);
                std::cout << "Applied " << percent << "% discount\n";
            }
        } else {
            std::cerr << "Error: unknown command " << cmd << "\n";
            skip_line();
        }
    }
    return 0;
}
