# Topic 5 Exercise: A Key-Value Session

This exercise covers all of topic 5: classes, `public`/`private`, member functions, `const` member functions, constructors (initializer lists, default member initializers, delegating constructors), `explicit`, destructors and their order, `new[]`/`delete[]`, deleted copy operations, `static` members and reference members.

You'll build the core of a key-value server, minus the network. Read `LESSON.md` first.

## How this builds toward your server

This one builds toward the server more directly than anything so far. Three of the four pieces carry straight into milestone 1:

- **`LineBuffer` (Part A) is your server's receive buffer.** TCP gives you a stream of bytes, not lines. One `recv()` call can return half a command, or three and a half. A server appends whatever arrived to a buffer and pulls out every complete line. That's exactly this class, and you'll reuse it.
- **`KvStore` (Part B) is the server's data.** It's your topic 3 store rebuilt as a proper class, with no fixed array and a `const`-correct interface.
- **`Session` (Part C) is one client connection.** A real server will create one `Session` per connected client, all sharing one `KvStore`. Its destructor is where a connection's cleanup and logging go.
- **`main` (Part C) stands in for the socket loop.** It reads standard input in chunks of a size you choose on the command line, which is what `recv()` will do later. The tests run every input at several chunk sizes, and the output must be identical, just as a real server must behave the same however the network splits the bytes.
- **Part D** is the `explicit` work promised in topic 3. Two of its types (`Port`, `Endpoint`) are things your server code will need.

## Files

Unzip into `~/Projects/learn-cpp/kvsession/`.

| File | What it is |
|---|---|
| `line_buffer.h` | The `LineBuffer` class definition with the spec for every member. Provided. Don't change it, except for the one keyword in TODO 13. |
| `line_buffer.cpp` | Placeholder bodies. You implement them (TODOs 1 to 5). |
| `line_buffer_test.cpp` | Unit tests for `LineBuffer`. Provided. Don't change it. |
| `store.h` | The `KvStore` class with only its public functions declared. You finish the class (TODO 6). |
| `store.cpp` | Empty. You write the member function definitions (TODO 7). |
| `store_test.cpp` | Unit tests for `KvStore`. Provided. Don't change it. |
| `session.h` | The `Session` class definition. Provided. Don't change it, except possibly for the fix in TODO 10. |
| `session.cpp` | Partial. You write the commands (TODO 8) and the destructor (TODO 9), and fix a planted bug (TODO 10). Written answers go at the bottom. |
| `main.cpp` | Provided, with two planted bugs (TODOs 11 and 12). |
| `conversions.h`, `conversions_test.cpp`, `explicit_check.cpp` | Part D. |
| `run_tests.sh` | Builds `kvsession` and diffs all inputs at five chunk sizes. |
| `input-1.txt` .. `input-3.txt` | Test inputs. |
| `expected-1.txt` .. `expected-3.txt` | Expected standard output (the replies a client would see). |
| `expected-log-1.txt` .. `expected-log-3.txt` | Expected standard error (the server's log). |
| `expected-conversions.txt` | Expected output of `conversions_test`. |

## The protocol

The program reads bytes from standard input and treats them as what one client sent. They're split into lines at each `'\n'`. A `'\r'` right before the `'\n'` is removed too, so Windows line endings work. (Real network protocols like HTTP and Redis use `\r\n`.)

Each line is split into words at whitespace (the provided `split_words`). A line with no words, or whose first word starts with `#`, is skipped silently. Every other line is a **command**, even an invalid one, and counts toward the command total in the log.

Command words are case-sensitive and upper case. Keys and values are single words, case-sensitive.

| Command | Effect | Reply (stdout) |
|---|---|---|
| `SET key value` | Store value under key. Overwriting an existing key keeps its position. A new key goes at the end, unless the store is full | `OK`, or `ERR store full` if the key is new and the store already holds `kMaxKeys` (5) keys |
| `GET key` | Look up key | `VALUE v`, or `NOT_FOUND` |
| `DEL key` | Remove key. The others keep their order | `DELETED`, or `NOT_FOUND` |
| `COUNT` | | `COUNT n` |
| `KEYS` | List the keys in order | `KEYS` followed by a space and each key, all on one line. With no keys, just `KEYS` |
| `QUIT` | End the session. Nothing after it is handled. (Provided.) | `BYE` |

Errors are replies too, so they go to **stdout** with the provided `reply_error`, which prints `ERR ` plus the message and counts the error. `NOT_FOUND` is a normal reply, not an error.

- Wrong number of words: `ERR usage: ` plus the form exactly as shown in the table (`ERR usage: SET key value`, `ERR usage: GET key`, `ERR usage: DEL key`, `ERR usage: COUNT`, `ERR usage: KEYS`, `ERR usage: QUIT`).
- Any other first word: `ERR unknown command 'WORD'` (provided).

The server log goes to **stderr**, and has exactly three lines:

```
session 1 opened
session 1 closed: 15 commands, 0 errors
server stopped: 1 keys
```

- `session 1 opened` is printed by the `Session` constructor (provided).
- The `closed` line is printed by the `Session` **destructor** (TODO 9). If the session ended without a `QUIT` (the input just ran out), the line continues with `, no QUIT, N bytes unprocessed`, where N is how many bytes are still in the buffer (an incomplete last line with no `'\n'`). For example: `session 1 closed: 417 commands, 85 errors, no QUIT, 7 bytes unprocessed`.
- `server stopped: N keys` is printed by `main` after the session is over (provided).

## What you need to do

Rules for the whole exercise:

- `new[]` and `delete[]` only inside `LineBuffer`. Everywhere else, `std::string` and `std::vector` own memory for you. No `malloc`, no C arrays, no globals.
- No `<algorithm>` functions yet.
- Members are initialized in initializer lists or with default member initializers, never by assignment in a constructor body.
- Every member function that doesn't modify the object is `const`.
- Zero warnings under the course flags, no sanitizer output, and nothing from clangd in the editor.

### Part A: `LineBuffer` (`line_buffer.cpp`)

Read `line_buffer.h` carefully first, including the comments on the private members.

1. **TODO 1: the constructors.** The one that takes a capacity uses an initializer list for all three members, then allocates with `new[]` and adds one to `live_`. Remember that a request for 0 gives capacity 1. Where in the initializer list do you handle that, and does the order you allocate in matter given the declaration order (lesson 5.5)? The default constructor delegates (lesson 5.6).
2. **TODO 2: the destructor.** Free the array with the right form of `delete` (lesson 8) and subtract one from `live_`.
3. **TODO 3: the accessors.** `size`, `capacity`, `empty`, `pending`, `live_count`. One line each. `pending` returns a `std::string_view` of the bytes in use; build it from `data_` and `size_`.
4. **TODO 4: `append`.** Work out the needed size. If it's more than the capacity, double the capacity until it's enough, allocate a new array, copy the old bytes over, free the old array, and update the members (lesson 9.1 does the same with ints). Then copy the new bytes in. The test checks exact capacities, so double; don't just allocate "exactly enough".
5. **TODO 5: `next_line`.** Find the first `'\n'` in the bytes in use. If there isn't one, return `false` without touching anything. Otherwise build the line in `out` (without the `'\n'`, and without one `'\r'` before it), then shift the remaining bytes to the front of the array and reduce `size_`. The shift's source and destination overlap: which C function handles that?

Build and run the tests:

```
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined line_buffer.cpp line_buffer_test.cpp -o line_buffer_test
./line_buffer_test
```

**Goal for Part A:** `All LineBuffer tests passed`, zero warnings, no sanitizer output, no `[[maybe_unused]]` left. If the `live_count` tests fail, your constructor or destructor isn't doing its counting. If ASan reports a leak at exit, your destructor isn't freeing.

### Part B: `KvStore` (`store.h`, `store.cpp`)

6. **TODO 6: finish the class in `store.h`.**
   - (a) Declare the constructor. Decide whether it's `explicit` and write your one-line reason above it. (`store_test.cpp` only uses `KvStore store{3};`, which works either way.)
   - (b) Put `const` back on exactly the functions that don't change the store. The tests take the store by `const KvStore&` in places, so if you miss one, `store_test.cpp` won't compile, and the error message tells you which. But decide first, then let the compiler check you.
   - (c) Write the private section: a nested `struct Entry`, the vector, the max, and the `find_index` helper.
7. **TODO 7: write `store.cpp`.** Every function that looks up a key goes through `find_index`. `get` returns `&` of the value inside the vector. `keys` builds and returns a new vector. Your `find_index` will contain a range-for or index loop inside a `const` function: before you write the loop variable's type, work out what `auto&` would deduce there (lesson 4.3).

```
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined store.cpp store_test.cpp -o store_test
./store_test
```

**Goal for Part B:** `All KvStore tests passed`, zero warnings, no sanitizer output.

### Part C: `Session` and `main`

Once Parts A and B pass, build the whole program. The first build will show warnings; that's TODO 10.

```
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined line_buffer.cpp store.cpp session.cpp main.cpp -o kvsession
```

8. **TODO 8: the commands in `Session::handle_line`.** `SET`, `GET`, `DEL`, `COUNT`, `KEYS`. Follow the `QUIT` pattern: check the word count, then do it and reply. Use only `store_`'s public functions.
9. **TODO 9: `Session::~Session()`.** Print the `closed` line in the format above. Is `buffer_` still alive inside this function? (Lesson 7.4.)
10. **TODO 10: the constructor bug.** The compiler warns about `Session::Session`. Read the whole warning. Find out what `tag_` really contains, fix it (lesson 5.5 has two ways; pick the more robust one), and write a comment above the constructor explaining what was wrong. After this fix, the build must have zero warnings.
11. **TODO 11: the read loop bug.** Run `sh run_tests.sh`. Some chunk sizes pass and some fail, and for `input-1` it's the big chunk size that fails. Run `./kvsession 4096 < input-1.txt` and look at what comes out. The bug is in the `while` condition in `main`. To find it, look up what `std::istream::read` does when fewer bytes are left than you asked for (which flags it sets, and what `gcount()` returns), and remember what a stream's `operator bool` actually tests (topic 1's fail state). Fix it in `main` and explain it in a comment.
12. **TODO 12: the shutdown order bug.** Once the replies are right, the **log** still differs: `server stopped` comes out before `session 1 closed`. Fix it with the smallest change to `main` (lesson 7.3 and section 11) and explain it in a comment.

**Goal for Part C:** `sh run_tests.sh` prints 15 `PASS` lines, zero warnings, no sanitizer output.

What each input tests:

- `input-1.txt`: every command on the happy path, overwriting a key, extra spaces, a blank line, a comment, `DEL` of a missing key, and commands after `QUIT` that must be ignored.
- `input-2.txt`: every error reply; lower-case commands; filling the store, a sixth key refused, overwriting while full, and adding again after a `DEL`; a line of only tabs; an indented comment; a tab between words; and the last few lines with Windows `\r\n` endings, including an empty `\r\n` line.
- `input-3.txt`: a 5000-character value (much bigger than `LineBuffer`'s starting capacity), a 300-character key, about 400 commands, and no `QUIT`: the input ends with an incomplete line that has no `'\n'`, so the log must say `no QUIT, 7 bytes unprocessed`.

### Part D: explicit or not

13. **TODO 13: decide.** For each of these constructors, decide whether it should be `explicit`, add the keyword or not, and write a one-line reason in the comment above it. Use the three-part rule in lesson 6.5, and state which part decides it.
    - `Port(int)`, `Seconds(int)`, `Fraction(int, int = 1)` and `Endpoint(std::string_view, Port)` in `conversions.h`
    - `LineBuffer(std::size_t)` in `line_buffer.h`
    - your `KvStore` constructor in `store.h` (already done in TODO 6a, revisit it if you like)

    Then check that `conversions_test.cpp` compiles with zero warnings and its output matches:

    ```
    g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined line_buffer.cpp store.cpp conversions_test.cpp -o conversions_test
    ./conversions_test | diff - expected-conversions.txt
    ```

14. **TODO 14: predict, then check.** `explicit_check.cpp` has 11 numbered cases. **Before compiling any of them**, copy this table into the comment at the bottom of `session.cpp` and fill in the "Predicted" column with "compiles" or "error" for **your** choices in TODO 13. Then run:

    ```
    for n in 1 2 3 4 5 6 7 8 9 10 11; do
        if g++ -std=c++20 -fsyntax-only -DCASE=$n explicit_check.cpp 2>/dev/null; then
            echo "case $n: compiles"
        else
            echo "case $n: error"
        fi
    done
    ```

    and fill in "Actual". For each case you got wrong, add one sentence on why.

    | Case | Code | Predicted | Actual |
    |---|---|---|---|
    | 1 | `Port p = 8080;` | | |
    | 2 | `listen_on(16, 8080);` | | |
    | 3 | `set_timeout(30);` | | |
    | 4 | `print(add(half, 3));` | | |
    | 5 | `Fraction f = 2;` | | |
    | 6 | `return {"localhost", port};` in a function returning `Endpoint` | | |
    | 7 | `LineBuffer b = 64;` | | |
    | 8 | `report(10);` where `report` takes `const KvStore&` | | |
    | 9 | `std::string s = view;` | | |
    | 10 | `std::string s{view};` | | |
    | 11 | `std::string_view v2 = std::string{"temp"};` | | |

    Cases 9 to 11 don't depend on you: the standard library decided them. They're there so you can finally test the topic 3 confusion directly.

## Written questions

Answer in the comment block at the bottom of `session.cpp`, a few sentences each. Several of these are about weak spots from earlier topics, so be precise.

1. **The read loop (TODO 11).** On the final `read` of `input-1.txt` at chunk size 4096, how many bytes are actually read, which stream flags get set, and what does `gcount()` return? Why did the original `while` condition skip those bytes? Why does chunk size 1 never show the bug, and why do some other chunk sizes pass on some inputs by luck?
2. **Destruction order (TODO 12).** List, in order, every destructor that runs at the closing brace of `main` in the **original** code, including the members of `Session` (what does each one free?). Then explain what your fix changed. Why must `store` be declared before `session`, and what would go wrong (in principle) if the session's destructor used `store_` and the store had already been destroyed?
3. **The constructor bug (TODO 10).** What did `tag_` contain in the original code, and why? Why didn't moving `id_(id)` to the front of the initializer list help? Of the two possible fixes, which did you choose, and why is it more robust?
4. **const.** (a) In your `find_index`, what exact type does the loop variable have, and why? (b) Why does `get` return `const std::string*` and not `std::string*`? What would the compiler say if you tried to return `std::string*` from a `const` function? (c) Name one line in `store_test.cpp` that wouldn't compile if `size()` weren't `const`.
5. **Owner vs location.** Right after `SET name faris` in `input-1.txt`, draw (in ASCII) or describe where each of these lives (stack, heap, inside which object) and which object owns it: the `KvStore` object; the array of `Entry` elements; the characters of `name` and `faris` (careful: lesson 7.5); the `Session` object; the bytes in the `LineBuffer`. When `main` ends, which destructor frees each heap block?
6. **Pointer from `get`.** `GET` uses `const std::string* value = store_.get(...)`. Suppose code did this instead:

   ```cpp
   const std::string* v = store_.get("a");
   store_.set("z", "1");      // z is a new key
   std::cout << *v << '\n';
   ```

   Is this safe? Which topic 4 rule decides it? Now suppose the middle line were `store_.set("a", "new");` (overwriting the same key). Is `*v` safe then, and does it print the old or new value? Would your answer change if `v` were a `std::string_view` of the value instead of a pointer to the `std::string`?
7. **The copy experiment.** Temporarily comment out the `= delete` copy constructor line in `line_buffer.h`, and add `LineBuffer b2 = buffer;` near the end of `conversions_test.cpp`'s `main`. Build and run. Paste the first line of the ASan report and explain it with a picture of the two objects (lesson 9.2). Put both lines back the way they were.
8. **Explicit.** (a) Explain, in your own words and using the term copy-initialization, exactly why `std::string s = view;` doesn't compile but `std::string s{view};` does, and why the standard library made that choice. (b) Look at `Endpoint`'s constructor: `host_(host)` turns a `std::string_view` into a `std::string`. Why does that compile when case 9 doesn't? (c) Case 11 compiles. Is it correct code? What topic 3 problem does it show about implicit conversions that are cheap?

## Extra (optional)

- `next_line` shifts all remaining bytes left every time it takes a line. If a client sends 10,000 short lines in one chunk, how much copying does that do in total, roughly? Sketch (in words, no code needed) how a `start_` index could avoid most of the shifting, and when you'd still shift.
- A real server can't let a client grow the buffer forever by never sending `'\n'`. Where would you add a maximum line length, and what should the session reply?

## What to send back

Paste `line_buffer.cpp`, `store.h`, `store.cpp`, `session.cpp` (with the answers and the TODO 14 table), your fixed `main.cpp`, and the decisions part of `conversions.h` into the thread. Also paste the output of `sh run_tests.sh`. You don't need to finish everything in one go: Parts A and B can come back first.
