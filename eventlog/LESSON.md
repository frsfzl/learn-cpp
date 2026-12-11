# Topic 4: `std::vector`, `std::array` (and `std::span`)

Read this whole lesson first, then do the exercise in `HANDOUT.md`. The exercise uses every section below.

## 0. Where topic 3 left off

Your key-value store kept its entries like this:

```cpp
constexpr int kMaxEntries = 64;

struct Store {
    Entry entries[kMaxEntries];
    int count = 0;
};
```

That's the classic C pattern: a fixed-size array, plus a separate `count` saying how many slots are in use. It works, but it has three problems you've already felt:

1. **A hard limit.** Entry 65 gets `store full`. To raise the limit you recompile, and every `Store` then wastes space for entries it might never use.
2. **Bookkeeping by hand.** You had to keep `count` in sync with the array yourself. Forget `++count` once, or shift in the wrong direction when deleting, and the data is silently wrong. (You wrote the delete shift loop backwards on the first try. Everyone does.)
3. **The array doesn't know its own size.** Pass `entries` to a function and it decays to a pointer. The function also needs `count` passed separately.

In C, the fix for problem 1 is `malloc` plus `realloc` plus a capacity field, which is more bookkeeping, not less. In C++ the fix is `std::vector`: an array that grows as needed and keeps its own size. For the cases where the size really is fixed and known at compile time, there's `std::array`, which fixes problems 2 and 3 without any heap memory.

At the end of the exercise there's an optional Part C where you swap the `Entry entries[64]` in your topic 3 store for a vector and the `store full` error disappears.

## 1. What's wrong with C arrays (quick recap)

You know these, so just the list:

- **Fixed size**, chosen at compile time (ignoring VLAs, which C++ doesn't have).
- **Decay.** Almost any use of an array name turns it into a pointer to the first element. Passing to a function, assigning to a pointer, arithmetic. The size is lost.
- **The `sizeof` trap.** Inside a function, `sizeof(param)` is the size of a pointer, not the array:

  ```cpp
  void f(int a[10]) {
      // a is really int*. sizeof a is 8, not 40.
  }
  ```

- **No copy, no assign, no compare.** `int b[3] = a;` doesn't compile. `a == b` compiles but compares addresses.
- **No bounds checking.** `a[10]` on a 10-element array is undefined behavior, and usually "works" until it doesn't.

## 2. `std::array`: a C array that behaves like a value

### 2.1 What it is in memory

Include `<array>`. A `std::array<int, 5>` is, for real, just this:

```cpp
struct array_int_5 {
    int _elements[5];
};
```

A C array wrapped in a struct. No pointer, no heap, no size field. The size `5` is part of the **type**, so the compiler always knows it and it costs nothing to store.

```
  std::array<int, 5> a{10, 20, 30, 40, 50};   (on the stack)

  +----+----+----+----+----+
  | 10 | 20 | 30 | 40 | 50 |      exactly 20 bytes, same as int[5]
  +----+----+----+----+----+
```

Wrapping it in a struct is the whole trick. Structs in C can be copied with `=`, passed by value, and returned from functions, and they never decay to a pointer. So `std::array` gets all of that for free.

Note the two template arguments: the element type and the count. `std::array<int, 5>` and `std::array<int, 6>` are **different types**, just like `int[5]` and `int[6]` are.

### 2.2 Creating one, and the uninitialized trap

```cpp
std::array<int, 5> a{10, 20, 30, 40, 50};   // all five given
std::array<int, 5> b{1, 2};                 // 1, 2, 0, 0, 0  (rest are zeroed)
std::array<int, 5> c{};                     // 0, 0, 0, 0, 0
std::array<int, 5> d;                       // GARBAGE, like int d[5]; in C
```

The last line is the trap. Because `std::array` is just a C array inside a struct, a local one with no initializer is as uninitialized as a local `int d[5];` in C. Always write `{}` when you want zeros. The exercise's `histogram` function needs exactly this.

### 2.3 Using it

```cpp
std::array<int, 5> a{10, 20, 30, 40, 50};

std::cout << a.size() << '\n';   // 5. Always correct, even inside a function.
std::cout << a[0] << '\n';       // 10. No bounds check, same as C.
std::cout << a.at(7) << '\n';    // bounds-checked: throws std::out_of_range
std::cout << a.front() << ' ' << a.back() << '\n';   // 10 50

for (int x : a) {                // range-for works, because the size is known
    std::cout << x << ' ';
}
```

`a.at(i)` checks the index and throws an exception if it's out of range. We haven't covered exceptions, so for now just know that an uncaught exception ends the program with a message instead of silently reading garbage. `[]` does no check, exactly like C. Use `[]` when you've already made sure the index is valid (which is most of the time), and `at` when you want a safety net while learning.

### 2.4 Copying, comparing, passing

```cpp
std::array<int, 3> a{1, 2, 3};
std::array<int, 3> b = a;        // a real copy of all three ints
b[0] = 99;                       // a is unchanged: {1, 2, 3}
bool same = (a == b);            // compares element by element: false
```

Passing to functions follows the topic 2 rules. By value copies all the elements (fine for small arrays, wasteful for big ones). By `const&` gives read-only access with no copy:

```cpp
int total(const std::array<int, 5>& a) {
    int t = 0;
    for (int x : a) {
        t += x;
    }
    return t;
}
```

The annoyance: this function only accepts arrays of **exactly** 5 ints, because the size is part of the type. Section 7 (`std::span`) fixes that.

Returning a `std::array` from a function by value is normal and fine. The compiler builds the result directly in the caller's variable in most cases. The exercise's `histogram` returns one.

### 2.5 When to use it

Use `std::array` when the count is fixed by the problem, not by a guess. Days of the week, the 5 buckets of a histogram, the 4 bytes of an IPv4 address, a 3x3 board. If you find yourself writing `count` next to it, you wanted a vector.

## 3. `std::vector`: an array that grows

### 3.1 What it is in memory

Include `<vector>`. A `std::vector<int>` **owns** a heap buffer, like `std::string` did in topic 3. Conceptually it's this C struct (libstdc++ actually stores three pointers, but it's the same information):

```c
struct vector_int {
    int*   data;       // the heap buffer
    size_t size;       // how many elements are in use
    size_t capacity;   // how many fit in the buffer before it must grow
};
```

Picture after `std::vector<int> v{7, 8, 9};` and then `v.reserve(5);`:

```
  v (on the stack, 24 bytes)              heap
 +------------------+         +-----+-----+-----+-----+-----+
 | data   ----------+-------> |  7  |  8  |  9  |  ?  |  ?  |
 | size     = 3     |         +-----+-----+-----+-----+-----+
 | capacity = 5     |           in use: 3        spare: 2
 +------------------+
```

This is exactly your topic 3 `Store`: an array plus a count. The differences are that the array lives on the heap, the vector keeps `size` correct for you, and when it runs out of room it gets a bigger buffer by itself. When `v` goes out of scope, the buffer is freed automatically (topics 5 and 6 explain how).

Unlike `std::string`, there's no small-buffer trick: even a 1-element vector uses the heap. An empty vector usually has `data = nullptr` and allocates nothing.

### 3.2 Creating one, and the parentheses trap

```cpp
std::vector<int> a;                 // empty: size 0
std::vector<int> b{7, 8, 9};        // three elements: 7, 8, 9
std::vector<int> c(5);              // FIVE elements, all 0
std::vector<int> d(5, -1);          // five elements, all -1
std::vector<int> e{5};              // ONE element: 5
```

Look closely at `c` and `e`. With braces, the values inside are the **elements**. With parentheses, the arguments are **(count)** or **(count, value)**. `std::vector<int> v(5)` and `std::vector<int> v{5}` mean very different things. This is the one place where "always use braces" from learncpp needs an exception: to make a vector of N copies of a value, you need parentheses.

### 3.3 Adding and removing at the end

```cpp
std::vector<int> v;
v.push_back(10);       // {10}
v.push_back(20);       // {10, 20}
v.push_back(30);       // {10, 20, 30}
v.pop_back();          // {10, 20}       removes the last element, returns nothing
int last = v.back();   // 20
v.clear();             // {}             size 0 (capacity usually unchanged)
bool none = v.empty(); // true
```

`push_back` copies its argument into the vector. The vector now owns that copy.

Calling `back()`, `front()` or `pop_back()` on an empty vector is undefined behavior, the same as reading `a[-1]` in C. Check `empty()` first.

### 3.4 How growth works, step by step

What happens when you `push_back` and `size == capacity`? Exactly what you'd write in C with `realloc`, except `realloc` can't be used for C++ objects in general, so the vector does it by hand:

1. Allocate a new, bigger buffer (libstdc++ doubles the capacity: 1, 2, 4, 8, 16, ...).
2. Copy (or move, topic 9) every element into the new buffer.
3. Add the new element.
4. Free the old buffer.
5. Point `data` at the new buffer.

Picture: `v` holds `{1, 2}` with capacity 2, then `v.push_back(3);`

```
 before:   data ----> [ 1 | 2 ]                        (old buffer at 0x1000)

 step 1:   data ----> [ 1 | 2 ]      [ ? | ? | ? | ? ] (new buffer at 0x2000)
 step 2:   data ----> [ 1 | 2 ]      [ 1 | 2 | ? | ? ]
 step 3:   data ----> [ 1 | 2 ]      [ 1 | 2 | 3 | ? ]
 step 4:   data ----> [ freed ]      [ 1 | 2 | 3 | ? ]
 step 5:              [ freed ]      [ 1 | 2 | 3 | ? ] <---- data
           size = 3, capacity = 4
```

Doubling means a long run of `push_back` calls copies each element only about once on average, so `push_back` is cheap "on average" (the term is *amortized constant time*). But look at step 4. **Everything that pointed into the old buffer now points at freed memory.** Section 5 is all about that.

If you know roughly how many elements are coming, `v.reserve(n)` grows the capacity to at least `n` up front, so no reallocation happens until you pass `n`. `reserve` doesn't change `size`. Don't confuse it with `resize`:

```cpp
std::vector<int> v;
v.reserve(100);   // size 0, capacity >= 100. No elements exist yet. v[0] is still UB.
v.resize(3);      // size 3: {0, 0, 0}. New elements are zeroed.
v.resize(1);      // size 1: {0}. Extra elements are dropped. Capacity doesn't shrink.
```

`resize` to a smaller size is how you "cut off the end" of a vector. You'll use it in `remove_below`.

### 3.5 Indexing and size

`v[i]`, `v.at(i)`, `v.front()`, `v.back()` work like on `std::array`. `v.size()` returns `std::size_t`, which is **unsigned**. That matters in index loops:

```cpp
for (int i = 0; i < v.size(); ++i) {    // warning: comparison of int and size_t
```

`-Wall` gives a `-Wsign-compare` warning here. Use `std::size_t i` for index loops (include `<cstddef>`). And never write `for (std::size_t i = v.size() - 1; i >= 0; --i)`: an unsigned `i` is always `>= 0`, so that loop never ends, and if `v` is empty, `v.size() - 1` is a huge number. Better: prefer range-for whenever you don't need the index.

`v.data()` gives the raw `int*` to the buffer, for handing to C functions like `write()` later in the server.

### 3.6 Copying is deep, so pass by reference

```cpp
std::vector<int> a{1, 2, 3};
std::vector<int> b = a;    // new heap buffer, all elements copied
b.push_back(4);            // a is still {1, 2, 3}
bool same = (a == b);      // element by element: false
```

Same as `std::string`: a copy is a whole new buffer. Copying a vector of a million ints means allocating 4 MB and copying it. So the parameter rules from topic 2 matter even more now:

```cpp
int total(std::vector<int> v);                 // copies the whole vector every call. Avoid.
int total(const std::vector<int>& v);          // read-only, no copy. The usual choice.
void add_reading(std::vector<int>& v, int x);  // the function changes the caller's vector.
```

Returning a vector by value is fine, and it does **not** copy the elements:

```cpp
std::vector<int> evens_up_to(int n) {
    std::vector<int> out;
    for (int i = 0; i <= n; i += 2) {
        out.push_back(i);
    }
    return out;    // no element copy: the caller's variable takes over out's buffer
}
```

The returned vector hands its buffer pointer to the caller's variable instead of copying (that's a *move*, topic 9). So "return a vector by value" is the normal C++ way to give back a list of results. No out-parameters, no "caller allocates", no `malloc` and "remember to free". The exercise's `chunk` does this.

### 3.7 Inserting and erasing in the middle: iterators, briefly

To erase or insert anywhere but the end, the vector wants an **iterator** instead of an index. For a vector, think of an iterator as a pointer to an element. `v.begin()` points at element 0, and `v.end()` points one past the last element, like `a + n` in C.

```cpp
std::vector<int> v{10, 20, 30, 40};
v.erase(v.begin() + 1);          // removes 20:  {10, 30, 40}
v.insert(v.begin(), 5);          // inserts 5 at the front: {5, 10, 30, 40}
v.insert(v.end(), {1, 2});       // appends 1 and 2
```

`erase` keeps the order by shifting everything after the hole down by one. It's the shift loop you wrote by hand in topic 3, done for you. That also means it costs time proportional to the number of elements after the hole.

To append a whole other vector, use `insert` at `end()` with the other vector's range:

```cpp
std::vector<int> more{7, 8};
v.insert(v.end(), more.begin(), more.end());
```

Iterators get a full treatment in topic 10. For now: `v.begin() + i` means "the element at index i", and that's all the exercise needs.

### 3.8 Vectors of structs, vectors of vectors

A vector can hold any type that can be copied, including structs that contain strings and other vectors:

```cpp
struct Sensor {
    std::string name;
    std::vector<int> readings;
};

std::vector<Sensor> sensors;
sensors.push_back(Sensor{"temp", {21, 22}});
sensors[0].readings.push_back(19);
```

Memory picture. Each element of `sensors` is a full `Sensor` object (a `std::string` plus a `std::vector<int>`, so 32 + 24 = 56 bytes on g++), stored side by side in one heap buffer. Each of those in turn owns its own heap buffer of readings:

```
 sensors                 heap (sensors' buffer)
 +----------+     +----------------------------+----------------------------+
 | data  ---+---> | name: "temp"               | name: "humid"              |
 | size = 2 |     | readings: data --+         | readings: data --+         |
 | cap  = 2 |     +------------------|---------+------------------|---------+
 +----------+                        v                            v
                                   [21|22|19]                   [40|42]
```

A 2D vector, `std::vector<std::vector<int>>`, has the same shape: an outer buffer of inner vectors, each with its own row buffer. So unlike a C `int grid[3][4]`, the rows are **not** one contiguous block, and they can have different lengths. That's exactly what `chunk` returns: rows of `n`, with a shorter last row.

```cpp
std::vector<std::vector<int>> rows{{1, 2}, {3, 4}, {5}};
std::cout << rows.size() << '\n';      // 3 rows
std::cout << rows[2].size() << '\n';   // 1 value in the last row
std::cout << rows[1][0] << '\n';       // 3
```

## 4. Loops over vectors: `auto`, `auto&`, `const auto&`

This is your topic 2 weak spot, and with vectors it stops being academic.

```cpp
std::vector<Sensor> sensors = ...;

for (auto s : sensors) { ... }          // (1) s is a Sensor. A COPY of each element.
for (auto& s : sensors) { ... }         // (2) s is a Sensor&. The real element.
for (const auto& s : sensors) { ... }   // (3) s is a const Sensor&. Real element, read-only.
```

The rule from topic 2 again: **plain `auto` never deduces a reference.** It drops the `&` and the `const` and makes a fresh copy. With `Sensor`, a copy means copying the name string and allocating a new buffer for the whole readings vector, every iteration.

Two separate problems with (1):

- **It's slow**, silently. Thousands of allocations to print some names.
- **Changes are lost**, silently:

  ```cpp
  for (auto s : sensors) {
      s.readings.clear();    // clears the COPY. sensors is untouched.
  }
  ```

  It compiles, it runs, ASan is happy, and it does nothing. Only a test that checks the result catches it.

The same applies outside loops:

```cpp
Sensor* p = find_sensor(sensors, "temp");
auto copy = *p;       // a whole new Sensor. Changing copy doesn't touch the vector.
auto& real = *p;      // a reference to the Sensor inside the vector.
```

The habit to build: in a range-for, write `const auto&` by default. Write `auto&` when the loop body changes the elements. Write plain `auto` only for small cheap types like `int`, where a copy is what you want (`for (int x : v)` is fine and clearer). One of the two planted bugs in the exercise is exactly this.

## 5. Invalidation: the vector bug that ASan catches

Section 3.4 showed that when a vector grows, the old buffer is freed. Anything still pointing into the old buffer is now **dangling**: references, pointers, and iterators to elements alike. This is the `std::vector` version of topic 3's dangling `string_view`, and it's the most common vector bug in real code.

```cpp
std::vector<int> v{1, 2};           // capacity 2
int& first = v[0];                  // first refers into v's buffer
v.push_back(3);                     // size == capacity, so: new buffer, old one freed
std::cout << first << '\n';         // heap-use-after-free. UB.
```

Picture:

```
 before push_back:   first --+
                             v
             data ------>  [ 1 | 2 ]

 after push_back:    first --+
                             v
                           [ freed ]       data ------> [ 1 | 2 | 3 | ? ]
```

Which operations invalidate what (the short version):

| Operation | What becomes invalid |
|---|---|
| `push_back`, `insert`, `resize`, `reserve` that make the vector grow past its capacity | **every** reference, pointer and iterator into the vector |
| `push_back` without reallocation | nothing you could be holding (only `end()`) |
| `erase(it)`, `insert` without reallocation | everything at or after the position (those elements moved) |
| `clear`, `pop_back` | the removed elements |

You can't easily tell from the code whether a particular `push_back` will reallocate, so the safe rule is: **after anything that can add or remove elements, treat every reference, pointer and iterator into that vector as dead.** Look things up again afterwards, or hold an **index** instead (an index stays meaningful across reallocation; it just names a position).

Why ASan catches this but often misses topic 3's `string_view` bug: a reallocated vector buffer is freed with `delete`, and ASan puts freed memory in quarantine, so any read of it is reported. The only way to hide it is if no reallocation happens, for example because of an earlier `reserve`. That's why these bugs sometimes appear only with more data: with 2 sensors everything works; the third triggers a reallocation.

**A loop variant of the same bug:**

```cpp
for (const auto& x : v) {
    if (x > 10) {
        v.push_back(x / 2);   // UB: range-for holds iterators into v
    }
}
```

Range-for is really an iterator loop from `begin()` to `end()`. Adding or erasing elements inside it invalidates those iterators. Don't change a vector's size while range-for-ing over it.

## 6. Removing elements while keeping order

Three ways to delete every value below some threshold, worst to best:

**(a) `erase` in an index loop.** Works if you're careful not to skip the element that slides into the hole:

```cpp
std::size_t i = 0;
while (i < v.size()) {
    if (v[i] < threshold) {
        v.erase(v.begin() + i);   // everything after shifts down; don't advance i
    } else {
        ++i;
    }
}
```

Correct but slow: every erase shifts the whole tail. Removing k elements from n can cost about k times n moves.

**(b) The two-index (read/write) compaction.** One pass. A *read* index visits every element; a *write* index marks where the next keeper goes. Each keeper is copied down to the write position. At the end, cut off the tail with `resize`.

```
 v = {5, 1, 7, 2, 9}, keep values >= 5

 r=0: 5 keep  -> v[0]=5, w=1     [5 1 7 2 9]
 r=1: 1 drop                     [5 1 7 2 9]
 r=2: 7 keep  -> v[1]=7, w=2     [5 7 7 2 9]
 r=3: 2 drop                     [5 7 7 2 9]
 r=4: 9 keep  -> v[2]=9, w=3     [5 7 9 2 9]
 resize(3)                       [5 7 9]
```

Each element moves at most once, and `resize` to a smaller size never reallocates, so the buffer stays put. This is what you'll write in `remove_below`. It's also exactly how you'd do it in C, which is the point: you're learning what the library does for you.

**(c) The library: `std::erase_if` (C++20).** Does (b) for you, given a function that says which elements to remove. It needs a lambda (topic 11), so here's a preview, not something to use yet:

```cpp
std::erase_if(v, [threshold](int x) { return x < threshold; });
```

## 7. `std::span`: a view of contiguous elements

Topic 3 had `std::string_view`: a pointer plus a length, pointing at characters someone else owns, so one function could accept a `std::string`, a literal, or a piece of either. `std::span` (include `<span>`, C++20) is the same idea for any element type.

```cpp
int sum(std::span<const int> xs) {
    int total = 0;
    for (int x : xs) {
        total += x;
    }
    return total;
}
```

In memory, a `std::span<const int>` is just:

```c
struct span_const_int {
    const int* data;
    size_t     size;
};
```

That's the `(int* a, size_t n)` pair you pass in C, bundled into one parameter so they can't get out of sync. It owns nothing. And it converts automatically from all three kinds of array:

```cpp
std::vector<int> v{1, 2, 3};
std::array<int, 4> a{1, 2, 3, 4};
int c[2] = {5, 6};

sum(v);    // span of v's heap buffer, size 3
sum(a);    // span of a's elements, size 4
sum(c);    // span of c, size 2 (the size is kept, no decay!)
```

So `std::span<const int>` fixes the "only exactly 5 ints" problem from section 2.4, and it lets `stats.cpp` work for vectors and arrays alike.

The `const` inside the angle brackets matters: `std::span<const int>` means "I only read the elements", like `const int*`. A `std::span<int>` could change the caller's elements. For read-only parameters, always use `span<const T>`.

Useful operations: `size()`, `empty()`, `[i]`, `front()`, `back()`, range-for, and `subspan(offset, count)`, which gives a smaller view (like `string_view::substr`, and also copy-free):

```cpp
std::vector<int> w{100, 1, 2, 3, 100};
std::span<const int> all{w};
std::span<const int> middle = all.subspan(1, 3);   // views 1, 2, 3
```

To turn a span (or part of one) into an owned vector, construct the vector from the span's range:

```cpp
std::vector<int> copy(middle.begin(), middle.end());   // parentheses: (first, last)
```

`chunk` needs this.

**The same dangling rule as `string_view`.** A span is a pointer and a size. If the vector it views reallocates or dies, the span dangles. Use spans as function parameters (safe: the caller's vector outlives the call), and be suspicious of storing them.

One C++20 gotcha: you can't pass a braced list directly, `sum({1, 2, 3})` doesn't compile (C++26 fixes that). Put the values in a named vector or array first. The unit tests do this.

## 8. Splitting a line into words with `std::istringstream`

The exercise reads whole lines with `std::getline` (topic 3), then needs the words of each line. In topic 3 you wrote `next_token` by hand. This time there's a shortcut that also brings back an old friend, the stream failed state.

`std::istringstream` (include `<sstream>`) is an input stream that reads from a string instead of the keyboard. It has the same `>>` as `std::cin`, with all the same behavior:

```cpp
std::istringstream in{"ADD  temp 21\t22"};
std::string word;
while (in >> word) {
    std::cout << '[' << word << "]\n";
}
// [ADD]
// [temp]
// [21]
// [22]
```

`>> word` into a `std::string` skips whitespace (spaces, tabs, `'\r'`, `'\n'`), reads characters until the next whitespace, and stops. When there are no more words, the read fails, the stream goes into the failed state, and the `while` condition becomes false. That's how the loop ends.

This is worth connecting to the `std::cin` confusion from topics 1 and 2, because it's the same machinery, now in a stream you can see the whole content of:

- The stream has a buffer (here, a copy of the string) and a position in it.
- `>>` moves the position forward as it consumes characters.
- When a read can't succeed, the stream sets `failbit`. Every later read does nothing until you call `clear()`.

Try this experiment, it's the cin fail state in miniature:

```cpp
std::istringstream in{"12abc 7"};
int n = -1;
in >> n;          // reads "12", stops at 'a'. n = 12. NOT a failure.
in >> n;          // 'a' can't start an int: failbit set, n = 0. Position still at 'a'.
in >> n;          // stream is failed: does nothing. n stays 0.
in.clear();       // clear the failbit. Position is STILL at 'a'.
std::string junk;
in >> junk;       // reads "abc"
in >> n;          // reads 7
```

Two lessons. First, `>>` into an `int` happily accepts `12abc` as 12, which is why the exercise reads **strings** with `>>` and then checks each one with `parse_int` (which demands the whole word is a number). Second, the fail state isn't mysterious: the read couldn't make progress, so the stream flags itself and leaves the bad characters in place until you deal with them.

In the exercise, `split_words` reads words into a `std::vector<std::string>`. After that, a command's argument checks become size checks: `words.size() != 3` means a usage error, with no "is there anything left on the line?" logic at all.

## 9. Choosing

| You need | Use |
|---|---|
| A list whose size is decided at run time, or that grows | `std::vector<T>` |
| A fixed count that's part of the problem | `std::array<T, N>` |
| A function that reads any contiguous sequence of T | a `std::span<const T>` parameter |
| A function that changes the elements (not the count) of any contiguous sequence | `std::span<T>` |
| A function that adds or removes elements | `std::vector<T>&` |
| A plain C array | Only when talking to C APIs. Even then, `std::array` or `vector.data()` usually works. |

In this course, from now on: no C arrays, no `malloc`/`new` for arrays.

## Summary

- `std::array<T, N>` is a C array inside a struct: same memory, but it knows its size, copies with `=`, compares with `==`, and never decays. Write `{}` to zero it.
- `std::vector<T>` owns a heap buffer with a size and a capacity, like your `Entry[64]` plus `count`, except it grows by itself (allocate bigger, copy, free old).
- `v(5)` is five zeros. `v{5}` is one element, 5.
- `reserve` changes capacity only. `resize` changes size (and zeroes new elements).
- `size()` is unsigned: use `std::size_t` for index loops, or better, range-for.
- Copying a vector copies every element. Pass by `const&` or `&`. Returning by value is cheap.
- Plain `auto` copies. Use `const auto&` in range-for by default, `auto&` to modify.
- Growing a vector frees the old buffer: every reference, pointer, iterator and span into it dangles. After adding or removing, look things up again.
- Remove-while-keeping-order: read/write indexes, then `resize`. (`std::erase_if` later.)
- `std::span<const T>` is `string_view` for arrays: pointer plus size, views a vector, `std::array` or C array.
- `std::istringstream` is `std::cin` reading from a string: same `>>`, same fail state, same `clear()`.
