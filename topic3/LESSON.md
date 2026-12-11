# Topic 3: `std::string` and `std::string_view`

Read this whole lesson first, then do the exercise in `HANDOUT.md`. The exercise uses every section below.

## 0. Where topic 2 left off

Your inventory program read commands word by word with `>>`:

```cpp
char cmd[16];
while (std::cin >> std::setw(sizeof cmd) >> cmd) {
    ...
}
```

The problem: `>>` doesn't know where a line ends. If the input says `sell widget 4 junk`, the `sell` code reads `widget` and `4`, and then the loop reads `junk` as the next command. The program can't tell "a line had extra garbage" from "here is the next command", because `>>` treats newlines like any other whitespace.

The fix is a different way of reading:

1. Read one **whole line** into a string.
2. Pick that line apart yourself: first word, second word, the rest.
3. If anything is left over that shouldn't be, report it. The next line is untouched.

To do this comfortably you need a real string type that grows as needed, and a cheap way to look at pieces of it without copying. That's this topic. It's also exactly what your future server does: clients send lines of text, and the server splits each line into a command and arguments. The exercise for this topic is a small version of that server's command parser, minus the network.

## 1. What's wrong with C strings (quick recap)

You know these already, so just the list of pains `std::string` removes:

- **Fixed size.** `char name[20]` holds at most 19 characters. Longer input overflows or gets cut, so you pass `setw`, `sizeof`, or a length everywhere.
- **You manage the memory.** A string that must grow means `malloc`, `realloc`, `free`, and remembering who owns it.
- **Copying is not copying.** `char* b = a;` copies a pointer. Both names now share one buffer.
- **Comparison by function.** `a == b` compares addresses, so you must remember `strcmp(a, b) == 0`. (You hit exactly this bug in topic 2.)
- **Length costs a scan.** `strlen` walks to the `'\0'` every time.

## 2. `std::string`: a string that owns its characters

### 2.1 What it is in memory

Include `<string>`. A `std::string` is an object that **owns** a buffer of characters. Conceptually it's this C struct, plus code that manages it for you:

```c
struct string {
    char*  data;      // points at the characters (heap, usually)
    size_t size;      // how many characters are in use
    size_t capacity;  // how many fit before it must grow
};
```

Picture for `std::string s = "hello world, this is long";`:

```
  s (on the stack)                    heap
 +-----------------+         +------------------------------+
 | data  ----------+-------> | h e l l o   w o r l d , ... \0|
 | size     = 25   |         +------------------------------+
 | capacity = 25   |
 +-----------------+
```

What the class does for you:

- When you add characters and `size` would pass `capacity`, it allocates a bigger buffer, copies, and frees the old one (like your own `realloc` logic in C).
- When `s` goes out of scope, it frees the buffer automatically. No `free`. (How this works is topic 5 and 6: destructors and RAII.)
- It always keeps a `'\0'` after the last character, so it can hand the buffer to C functions.
- `size` is stored, so `s.size()` is instant. No scanning.

**Small string optimization (SSO).** Allocating for tiny strings would be wasteful, so short strings are stored *inside* the object itself, in space that would otherwise hold the pointer and capacity. With g++ (libstdc++), strings up to 15 characters live inside the 32-byte object and never touch the heap. You never see this in your code, but it matters for one bug later (section 4.6): bugs with freed string memory show up clearly in ASan for long strings and may hide for short ones.

### 2.2 Creating and copying

One statement per line, so you can see each step:

```cpp
std::string a = "hello";     // from a string literal
std::string b{a};            // b is a copy of a: its own buffer, same characters
std::string c;               // empty string, size 0
std::string d(3, 'x');       // "xxx"  (count, character)
```

Copying is a **deep copy**. After `std::string b{a};` there are two buffers. Changing `b` never affects `a`:

```cpp
b[0] = 'j';
std::cout << a << '\n';   // hello
std::cout << b << '\n';   // jello
```

Compare to C, where `char* b = a; b[0] = 'j';` changes both, because there is only one buffer.

The flip side: copying a long string costs an allocation plus a copy of every character. So you don't want to copy strings by accident. That's why the next section matters.

### 2.3 Passing strings to functions

Same reasoning as topic 2, applied to strings:

```cpp
void print_upper(std::string s);          // by value: copies the whole string on every call
void print_upper(const std::string& s);   // by const reference: no copy, read-only
void make_upper(std::string& s);          // by reference: function changes the caller's string
```

For a read-only string parameter, the classic choice is `const std::string&`. Section 4 shows an even better choice, `std::string_view`.

Returning a `std::string` by value is fine and normal:

```cpp
std::string greeting(const std::string& name) {
    return "Hello, " + name;
}
```

It looks like it copies the result out, but the compiler avoids that copy (the details are topic 8, move semantics). Don't try to return a pointer or reference to a local string to "save" a copy. That's a dangling pointer, exactly like returning a pointer to a local array in C.

### 2.4 Size, indexing, comparing

```cpp
std::string s = "hello";
std::cout << s.size() << '\n';    // 5   (s.length() is the same thing)
std::cout << s.empty() << '\n';   // 0   (true only when size() == 0)
char first = s[0];                // 'h', no bounds check, like a C array
char last = s.back();             // 'o'  (s.front() is s[0])
```

`s[i]` with a bad `i` is undefined behavior, same as C. `s.at(i)` checks the index and, if it's out of range, stops the program with an error message (`std::out_of_range`; this is an exception, which we'll cover later). Use `[]` when you know the index is valid, which is most of the time.

Comparison works on **contents**, with ordinary operators:

```cpp
std::string cmd = "quit";
if (cmd == "quit") { ... }        // true: compares characters, not addresses
if (cmd < "zebra") { ... }        // alphabetical (byte) order, like strcmp < 0
```

No more `strcmp(...) == 0`.

### 2.5 Building strings: `+` and `+=`

```cpp
std::string s = "key";
s += ':';                          // append a char       -> "key:"
s += "value";                      // append a literal    -> "key:value"
std::string t = s + " (" + "x" + ")";   // "key:value (x)"
s.push_back('!');                  // same as s += '!'
s.clear();                         // now empty, size 0
```

Two gotchas:

1. **At least one side of `+` must be a `std::string`.** `"a" + "b"` doesn't compile: both are `const char*` (C pointers), and you can't add two pointers. `std::string{"a"} + "b"` is fine. In a chain like `s + " (" + "x"`, it works because `+` goes left to right and `s + " ("` already produces a `std::string`.
2. **In C++20, `std::string + std::string_view` doesn't compile** (it was only added in C++26). Convert the view first: `"bad key '" + std::string{key} + "'"`. You'll write exactly that in the exercise.

### 2.6 Searching and substrings

`find` returns the **index** where something starts. If it's not there, it returns the special value `std::string::npos`:

```cpp
std::string line = "name=Ada Lovelace";
std::size_t eq = line.find('=');            // 4
std::size_t x = line.find("xyz");           // std::string::npos
if (x == std::string::npos) {
    std::cout << "not found\n";
}
```

Compare to C: `strchr`/`strstr` return a pointer or `NULL`. C++ returns an index or `npos`. `npos` is the largest `std::size_t` value, so it can never be a real index. Always compare with `npos`, never with `-1` or `0`.

Useful relatives:

| Call | Returns the index of |
|---|---|
| `s.find(x)` | first occurrence of char or string `x` |
| `s.find(x, start)` | first occurrence at or after `start` |
| `s.rfind(x)` | last occurrence |
| `s.find_first_of(" \t")` | first character that is **any** of the listed ones |
| `s.find_first_not_of(" \t")` | first character that is **none** of the listed ones |

`substr(pos, len)` returns a **new** string (a copy) of `len` characters starting at `pos`. If you leave out `len`, you get everything to the end:

```cpp
std::string key = line.substr(0, eq);       // "name"            (copy)
std::string value = line.substr(eq + 1);    // "Ada Lovelace"    (copy)
```

C++20 added prefix and suffix checks:

```cpp
if (line.starts_with("name=")) { ... }
if (line.ends_with(".txt")) { ... }
```

(`s.contains(x)` exists only from C++23, so with `-std=c++20` use `s.find(x) != std::string::npos`.)

### 2.7 Looping over characters

Two ways. The index loop needs `std::size_t`, because `s.size()` is unsigned and g++ warns (`-Wsign-compare`, which in C++ is part of `-Wall`) if you compare it with an `int`:

```cpp
for (std::size_t i = 0; i < s.size(); ++i) {
    std::cout << s[i];
}
```

The **range-for** loop visits each element in order. It's the C++ way when you don't need the index:

```cpp
for (char c : s) {          // c is a copy of each character
    std::cout << c;
}

for (char& c : s) {         // c is a reference to each character in s
    if (c == ' ') {
        c = '_';            // changes s itself
    }
}
```

This is topic 2 again: without `&`, `c` is a copy and changing it does nothing to `s`. With `&`, `c` is another name for the real character.

### 2.8 Numbers to and from strings

**Number to string:** `std::to_string(42)` gives `"42"`. It works for all the integer and floating types.

**String to number:** there are three options, and only one is a good fit for this topic:

- `std::stoi(s)`: reports errors by throwing exceptions, which we haven't covered. It also silently accepts `"12abc"` as 12. Skip it for now.
- `atoi` / `strtol` from C: `atoi` has no error reporting at all, and `strtol` needs a null-terminated string. That turns out to be a problem with `string_view` (section 4.4).
- **`std::from_chars`** (C++17, header `<charconv>`): this is the one. No exceptions, no allocation, no dependence on locale, and it works on a range of characters, not a null-terminated string.

How `from_chars` works. You give it a range of characters (a pointer to the first, a pointer **one past** the last) and a variable to fill:

```cpp
#include <charconv>

std::string text = "123xyz";
int value = 0;
const char* first = text.data();
const char* last = text.data() + text.size();
std::from_chars_result r = std::from_chars(first, last, value);
```

It reads as many characters as form a number, then gives you back a small struct with two fields:

- `r.ec`: an error code. `std::errc{}` (a "zero" error code) means success. `std::errc::invalid_argument` means there was no number at the start at all. `std::errc::result_out_of_range` means the digits were there but the number didn't fit in the type.
- `r.ptr`: points at the first character it **didn't** use.

So for `"123xyz"`, you get success, `value == 123`, and `r.ptr` pointing at `x`. That's the C `strtol` "endptr" idea. To demand that the **whole** string is a number, check both things:

```cpp
bool ok = (r.ec == std::errc{}) && (r.ptr == last);
```

Details to know: `from_chars` accepts a leading `-`, but **not** a leading `+` and **not** leading spaces. On failure it leaves `value` unchanged.

### 2.9 Handing a `std::string` to C code

`s.c_str()` returns a `const char*` to the null-terminated buffer, for C functions like `printf("%s", s.c_str())` or POSIX calls (you'll need this for sockets later). The pointer stays valid only until you change or destroy `s`, because growing the string may move its buffer.

## 3. Reading whole lines with `std::getline`

### 3.1 The basic loop

```cpp
std::string line;
while (std::getline(std::cin, line)) {
    // line holds one line of input, WITHOUT the '\n'
}
```

What `std::getline(std::cin, line)` does:

1. Clears `line`.
2. Reads characters into it until it reaches `'\n'` or end of input. The string grows as needed: no buffer size, no truncation, no `setw`.
3. Reads and throws away the `'\n'`. It is **not** stored in `line`. (Unlike `fgets`, which keeps it.)
4. Returns the stream. In a `while` condition the stream counts as true if the read worked, and false once there's nothing left to read. Same idea as `while (std::cin >> x)` from topic 1.

A blank line gives you an empty string, and the loop keeps going. A last line with no `'\n'` at the end is still delivered. The loop stops only when there's truly nothing left.

Reusing one `line` variable for the whole loop is normal and efficient: after the first few lines its buffer is big enough, and later reads reuse that same memory. Remember this fact. It's the cause of the bug in written question 3 of the exercise.

### 3.2 Why this fixes the failed-stream mess (cin fail state, one more time)

This keeps coming up, so here it is clearly, once more.

When you do `std::cin >> n` with an `int n` and the next input is `abc`:

1. `>>` skips whitespace, sees `a`, and can't make an int out of it.
2. It sets `n` to 0 and turns on the stream's **failbit**.
3. It leaves `abc` **in the input**. Nothing is consumed.
4. While failbit is on, **every** later read on `std::cin` does nothing and fails immediately. The stream is stuck.
5. To recover you need two steps: `std::cin.clear()` turns failbit off, and then `std::cin.ignore(..., '\n')` throws away the bad `abc` that's still sitting there. Without the second step, the very next `>> n` sees `abc` again and fails again.

Now compare `getline` into a `std::string`. Any sequence of characters is a valid string, so reading a line **cannot fail because of bad content**. The only way it fails is end of input. All the "is this a number?" questions move to your own code, working on a string you already have:

```cpp
// old way: the stream itself breaks on bad input
std::cin >> amount;                // "lots" -> failbit, stuck until clear() + ignore()

// line-based way: the stream never breaks; your parser just says no
if (!parse_int(token, amount)) {   // "lots" -> returns false
    // report the error; the next getline works normally
}
```

That's a big reason line-based input is the standard pattern for anything that reads commands, including network servers.

### 3.3 Don't mix `>>` and `getline` (or know the trap)

```cpp
int n;
std::cin >> n;                 // input "3\nhello\n": reads 3, leaves "\nhello\n"
std::getline(std::cin, line);  // reads up to the first '\n': line is EMPTY
```

`>>` stops right before the newline, so the next `getline` sees that newline immediately and returns an empty line. The fix is either not mixing them (read everything with `getline` and parse), or calling `std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n')` after the `>>`. The exercise only uses `getline`.

### 3.4 Windows line endings

A file saved on Windows ends lines with `"\r\n"`. `getline` removes the `'\n'` but leaves the `'\r'`, so `"GET n\r"` arrives with an invisible `'\r'` on the end. If you trim whitespace (and count `'\r'` as whitespace), it disappears. One line of the exercise's `input-2.txt` has a Windows line ending on purpose. Network protocols often use `"\r\n"` too, so this habit will pay off later.

## 4. `std::string_view`: looking without copying

### 4.1 The problem it solves

Say you write a read-only helper the classic way:

```cpp
bool is_command(const std::string& word);

is_command("QUIT");     // builds a temporary std::string from the literal, then passes it
```

To pass `"QUIT"`, C++ must create a temporary `std::string` (for long literals, that means a heap allocation) just so the function can look at it. And when you parse a line with `substr`, every piece is a new string: more allocations and copies, only to read characters that already exist in `line`.

In C you'd avoid this by passing a pointer and a length into the existing buffer: `const char* p, size_t n`. `std::string_view` is exactly that pair, packaged as a type.

### 4.2 What it is in memory

Include `<string_view>`. A `std::string_view` is two fields: a pointer to the first character and a length. It **doesn't own** the characters and **can't change** them. It's a read-only window onto characters that live somewhere else.

```cpp
std::string line = "  SET user:1 Ada  ";
std::string_view all = line;                 // window onto all of line
std::string_view cmd = all.substr(2, 3);     // window onto "SET", no copy
```

```
 line (owns the buffer)
 +--------+      +---+---+---+---+---+---+---+---+---+---+---+---+---+---+---+---+---+---+---+
 | data --+----> |   |   | S | E | T |   | u | s | e | r | : | 1 |   | A | d | a |   |   |\0 |
 | size 18|      +---+---+---+---+---+---+---+---+---+---+---+---+---+---+---+---+---+---+---+
 +--------+        ^       ^
                   |       |
 all: ptr ---------+       |      size 18
 cmd: ptr -----------------+      size 3
```

Because it's just two words (16 bytes), you pass `std::string_view` **by value**, not by `const&`. Copying the view copies the pointer and length, never the characters.

It converts automatically from all the usual things, so one parameter type accepts them all with no allocation:

```cpp
void show(std::string_view s);

std::string name = "Ada";
show(name);       // from std::string: view of name's buffer
show("literal");  // from a string literal: view of the literal itself
show(cmd);        // from another view
```

**Rule:** for a read-only string parameter, prefer `std::string_view` over `const std::string&`.

### 4.3 Operations

Most read-only `std::string` operations exist on views too, and the ones that "cut" return views instead of copies:

```cpp
std::string_view v = "  hello world  ";
v.size();                        // 15
v.empty();                       // false
v[2];                            // 'h'
v.front();                       // ' '
v.find("world");                 // 8
v.starts_with("  he");           // true
v.substr(2, 5);                  // "hello": a VIEW, nothing copied
v == "  hello world  ";          // true, compares characters
```

Two operations exist only on views. They **move the window**, they don't touch any characters:

```cpp
v.remove_prefix(2);              // window now starts 2 characters later: "hello world  "
v.remove_suffix(2);              // window now ends 2 characters earlier: "hello world"
```

Think of the view as a pointer and a length: `remove_prefix(n)` does `ptr += n; size -= n;`, and `remove_suffix(n)` does `size -= n;`. That's all. You'll build `trim` from exactly these two calls.

A `std::string` and a `std::string_view` compare directly with `==`, so `entry.key == key` works when one is a string and the other a view.

### 4.4 A view is NOT null-terminated

A view of `"SET"` inside `line` is followed by `' '`, not `'\0'`. So:

```cpp
std::string_view cmd = all.substr(2, 3);
printf("%s\n", cmd.data());      // WRONG: prints "SET user:1 Ada  " (runs to line's '\0')
std::cout << cmd << '\n';        // right: prints "SET", cout respects the length
```

Any C function that expects a null-terminated string (`printf("%s")`, `strtol`, `atoi`, `strcmp`) will read past the end of the view. That's why `std::from_chars` is the right parser here: it takes `[first, last)`, so you give it `v.data()` and `v.data() + v.size()` and it stops exactly at the end of the view.

### 4.5 Getting a real string back

When you need to keep the characters, make a `std::string` from the view. This copies, and it's deliberately **explicit**: a view never silently turns into a string, so every copy is visible in your code.

```cpp
std::string_view v = "hello";
std::string s{v};                // copy into a new string
std::string t = std::string{v};  // same
s = v;                           // assigning a view into an existing string also works, and copies
```

### 4.6 The danger: dangling views

A view doesn't own anything. If the characters it points at are freed or moved, the view points at garbage. This is the C dangling-pointer bug in a new outfit, and it's the one thing to really watch for with `string_view`.

**Case 1: a view of a temporary.**

```cpp
std::string first = "Ada";
std::string_view v = first + " Lovelace";   // the result of + is a temporary std::string
std::cout << v << '\n';                     // BUG: that temporary was destroyed at the ';'
```

`first + " Lovelace"` creates a temporary `std::string`. `v` views its buffer. At the end of the statement the temporary is destroyed and its buffer freed. `v` now dangles.

**Case 2: returning a view of something local.**

```cpp
std::string_view make_label(std::string_view name) {
    std::string label = "[" + std::string{name} + "]";
    return label;                   // BUG: label is destroyed when the function returns
}
```

Same as returning a pointer to a local array in C. The return type should be `std::string`.

**Case 3: keeping a view after the source changes.**

```cpp
std::string line;
std::string_view saved;
std::getline(std::cin, line);    // line = "first"
saved = line;                    // saved views line's buffer
std::getline(std::cin, line);    // line's buffer now holds "second"
std::cout << saved << '\n';      // BUG: prints "secon" (5 chars of the new contents) or garbage
```

`line` reused its buffer (or reallocated it, which is worse: then `saved` points at freed memory). This is like keeping a pointer into a `char buf[]` that you keep re-reading into with `fgets`.

**How these bugs show up.** ASan catches the ones where the memory was freed from the heap ("heap-use-after-free"). But remember SSO from section 2.1: a short temporary string keeps its characters inside the object on the stack, so the same bug might print the right thing by luck and go unnoticed. Case 3 often doesn't crash at all: the buffer is still alive, it just holds different characters. clangd (which uses clang) also warns about some of these in the editor ("returning address of local temporary object"), even when g++ says nothing. Read clangd's warnings.

**The rules that keep you safe:**

1. Use `std::string_view` for **function parameters** and **short-lived local variables** while parsing.
2. Return a `std::string_view` only when it points into something the **caller** passed in and owns (like `trim(s)`, which returns a window onto `s`). If the function **creates** new characters, return `std::string`.
3. Anything you **store** (in a struct, an array, for later) should be a `std::string`, so it owns its own copy.

### 4.7 `auto` with strings (your topic 2 weak spot, applied)

Each of these is worth getting exactly right, because the difference is a copy or a dangling view:

```cpp
auto a = "hello";               // const char*  (a literal is a C array, which decays to a pointer)
                                //   NOT std::string
std::string name = "Ada";
const std::string& ref = name;
auto b = ref;                   // std::string: a full COPY. auto drops the & and the top-level const
auto& c = ref;                  // const std::string&: no copy. With auto&, the const is kept,
                                //   because it's part of what the reference refers to
auto d = std::string_view{name};   // std::string_view: a window onto name
```

So `auto copy = some_const_string_ref;` silently allocates and copies. When you want a reference, write `auto&` or `const auto&`.

## 5. Putting it together: a small parsing example

Here is how the pieces combine, on a different problem from the exercise. It reads lines like `name = Ada Lovelace` and prints the key and value, skipping lines with no `=`:

```cpp
#include <iostream>
#include <string>
#include <string_view>

int main() {
    std::string line;
    int line_no = 0;
    while (std::getline(std::cin, line)) {
        ++line_no;
        std::string_view text = line;                 // window onto the whole line
        std::size_t eq = text.find('=');
        if (eq == std::string_view::npos) {
            std::cerr << "line " << line_no << ": missing '='\n";
            continue;
        }
        std::string_view key = text.substr(0, eq);    // view, no copy
        std::string_view value = text.substr(eq + 1); // view, no copy
        std::cout << "key [" << key << "] value [" << value << "]\n";
    }
    return 0;
}
```

Note that the keys and values here still include the spaces around `=`. In the exercise you'll write `trim` to fix that. Also note that nothing is ever copied: `line` owns the characters, and everything else is a view into it. That's safe here because every view is used before the next `getline` overwrites `line`.

## Summary

- `std::string` owns a growing buffer, copies deeply, compares with `==`, concatenates with `+`, searches with `find` and `npos`, and frees itself.
- Read input as whole lines with `std::getline`. The stream then only fails at end of input, and all validation becomes your own parse functions returning `bool`.
- `std::string_view` is a pointer and a length: a cheap, read-only, non-owning window. Pass it by value. It's not null-terminated, so use `std::from_chars`, not C parsing functions.
- Views dangle if the string they look at is destroyed or changed. Store `std::string`, pass `std::string_view`.

Now open `HANDOUT.md`.
