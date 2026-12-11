# Topic 2 Exercise: Inventory Tracker

This exercise covers all of topic 2: references, `const` references, pointers that can be null, `const` with pointers, `auto` with references, and a first `const` member function. You'll finish a partial program called `inventory.cpp` that reads a list of items, then answers a sequence of commands that view and change the inventory.

## Files

All in this folder. Copy them into `~/Projects/learn-cpp/inventory/`.

| File | What it is |
|---|---|
| `inventory.cpp` | Partial implementation. Fill in every `TODO`. |
| `input-1.txt`, `input-2.txt` | Test inputs (items followed by commands). |
| `expected-1.txt`, `expected-2.txt` | Expected standard output for each input. |
| `expected-errors-2.txt` | Expected standard error for input 2. (Input 1 produces no errors.) |

## Program input

Everything comes from standard input. It starts with an integer `n` (1 to 50), then `n` items, each a name (no spaces, at most 19 characters), an integer quantity and a price:

```
4
widget 10 2.50
gadget 3 19.99
bolt 200 0.15
spring 45 0.80
```

After the items come commands, one per line, until `quit` or end of input.

## Commands

All money values print with two decimals (the provided `std::fixed << std::setprecision(2)` line handles that).

| Command | Effect | Output on success (stdout) |
|---|---|---|
| `list` | Print every item, in input order | `widget: 10 @ $2.50 = $25.00` per item (name, qty, price, value) |
| `value` | Sum of qty * price over all items | `Total value: $150.97` |
| `cheapest` | Item with the lowest price (first one wins on a tie) | `Cheapest: bolt at $0.15` |
| `restock NAME N` | Add N to NAME's quantity | `Restocked gadget, now 10 in stock` |
| `sell NAME N` | Remove N from NAME's quantity | `Sold 4 widget, now 6 in stock` |
| `discount P` | Reduce every price by P percent | `Applied 10.00% discount` |
| `quit` | End the program (exit status 0) | nothing |

### Errors

Every error goes to **`std::cerr`**, never `std::cout`, and the program keeps going. Check in this order for `restock` and `sell`:

1. N is not a number: `Error: expected a number`. The stream is now in a failed state. You must recover it (`std::cin.clear()`) and throw away the rest of the line (`skip_line()`), or every later read will fail too. The same applies to a bad `P` in `discount`.
2. N is zero or negative: `Error: amount must be positive`
3. No item has that name: `Error: no item named sprocket`
4. (`sell` only) Not enough stock: `Error: only 5 lamp in stock`. Quantity stays unchanged.

Any other command word: `Error: unknown command fly`, then `skip_line()`.

## What you need to do

The starter code reads the items and runs the command loop. You write the rest.

**You choose every parameter and return type** in TODOs 2 to 6. That's the main point of the exercise. For each parameter, pick one of: by value, `T&`, `const T&`, `T*`, `const T*`. Above each function, write a one-line comment saying why.

1. **TODO 1: `Item::value()`.** A member function returning `qty * price`. Mark it so it can't modify the Item, which also lets it be called through a `const Item&`.
2. **TODO 2: `print_item(item)`.** Prints one item in the `list` format. Uses `value()`.
3. **TODO 3: `find_item(items, count, name)`.** Returns the item with that name, or "nothing" if there isn't one. Use `std::strcmp` to compare names. The caller will modify the result (restock/sell), so the return type must allow that.
4. **TODO 4: `find_cheapest(items, count)`.** Returns the cheapest item. It only reads, and its signature must guarantee that, return type included.
5. **TODO 5: `inventory_value(items, count)`.** Returns the total value.
6. **TODO 6: `restock(item, amount)` and `sell(item, amount)`.** `sell` returns `bool`: false (and changes nothing) if there isn't enough stock. Neither function prints anything. Printing is main's job.
7. **TODO 7: fix the bug in `apply_discount`.** The discount never sticks. Fix it with the smallest change you can, and explain the bug in a comment.
8. **TODO 8: the command loop.** Dispatch each command, call your functions, print results and errors as described above.

Rules:
- No global variables. No `new`/`malloc`. No `std::string` or `std::vector` yet (topics 3 and 4).
- Must compile with **zero warnings** under the course flags, and run with no sanitizer errors.

## Building and testing

```
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined inventory.cpp -o inventory

./inventory < input-1.txt > output.txt
echo $?                       # should print 0
diff output.txt expected-1.txt

./inventory < input-2.txt > output.txt 2> errors.txt
echo $?
diff output.txt expected-2.txt
diff errors.txt expected-errors-2.txt
```

No output from `diff` means you match. Input 2 exercises every error path, the `std::cin.clear()` recovery, and the discount bug (before you fix TODO 7, the prices in its `list` won't change).

## Written questions

Answer these in a comment block at the bottom of `inventory.cpp`, a few sentences each.

1. `find_item` returns something that can be "nothing," while `restock` and `sell` take an `Item&`. Why is a pointer right for one and a reference right for the other?
2. `find_cheapest` takes a `const Item*`. Try making it return a plain `Item*` instead. What does the compiler say, and why is that rule a good thing?
3. In main, if you write `auto c = find_cheapest(items, count);`, what is the exact type of `c`? `auto` drops `const`, so why does this `const` survive?
4. Why couldn't `print_item` call `value()` if you left `const` off the member function in TODO 1? Try it and paste the error.
5. During `restock cable lots`, what state is `std::cin` in after the failed read, and what would happen to the rest of input-2 if you forgot `std::cin.clear()`? Try it.

When you're done, paste your `inventory.cpp` (with answers) into the thread for review.
