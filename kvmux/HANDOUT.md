# Topic 7 Exercise: kvmux, a multi-client key-value server without the network

This exercise covers all of topic 7: move constructors and move assignment, `std::move`, moved-from states, `noexcept` moves and `std::vector`, the rule of zero and the rule of five, copy-and-swap, returning by value, sink parameters, and the owner-vs-location bugs that moves and vectors create. Read `LESSON.md` first, and do the `tracer.cpp` experiment (lesson section 15) before you start.

You'll build **kvmux**, a key-value server that serves several clients at once. Each client is a file of commands instead of a network connection. kvmux reads from the clients **in turn, a small chunk at a time**, so commands arrive split across reads and interleaved between clients, exactly like they will from real sockets. Every client shares one `KvStore`. When all clients have gone, kvmux saves the store to a snapshot file with your `AtomicFile`.

## How this builds toward your server

This is the closest thing to milestone 1 you can write without sockets. Almost every piece carries over:

- **`Fd` (Part A) becomes movable**, so it can live in a `std::vector`. `read_some` is the call the server makes when `poll()` says a client has sent something: read what has arrived, no more. In milestone 1 it becomes `recv()` on a socket, with the same "0 bytes means the other side has gone" rule.
- **`ByteBuffer` (Part B) is the per-client receive buffer.** One per client. It grows as bytes arrive and shrinks from the front as lines are handled.
- **`AtomicFile` (Part C) becomes movable**, so a function can prepare a snapshot and hand it back to the caller to commit.
- **`LineBuffer` and `Connection` (Part D) are the server's per-client state**, and the rule-of-zero lesson in TODO 6 is the one that makes `std::vector<Connection>` fast and safe.
- **`serve()` (Part E) is the server's main loop.** In milestone 1, "visit every client in turn" becomes "`poll()` all client sockets and visit the ready ones", and `JOIN` becomes `accept()`. The use-after-free in TODO 10 is the single most common bug in a hand-written poll loop. You'll have fixed it once before you meet it for real.

## Files

Unzip with `unzip topic7.zip -d ~/Projects/learn-cpp/`, which creates `~/Projects/learn-cpp/kvmux/`.

| File | What it is |
|---|---|
| `LESSON.md` | The lesson. |
| `tracer.cpp` | The experiment from lesson section 15. Predict, then run. |
| `fd.hpp` | `Fd` with three new declarations: move constructor, move assignment, `read_some`. Provided. Don't change it. |
| `fd.cpp` | The topic 6 functions (reference version, or paste in yours) and three placeholders: TODOs 1 to 3. |
| `fd_test.cpp` | Topic 6's `Fd` tests plus new ones for moving and `read_some`. Provided. |
| `byte_buffer.hpp`, `byte_buffer.cpp` | Nearly empty. You design and write `ByteBuffer` from scratch (TODO 4). |
| `byte_buffer_test.cpp` | Unit tests for `ByteBuffer`. Provided. Read it as part of the spec. |
| `atomic_file.hpp`, `atomic_file.cpp` | Topic 6's `AtomicFile` (reference version). TODO 5 makes it movable. |
| `atomic_file_test.cpp` | Topic 6's tests plus new ones for moving. Provided. |
| `line_buffer.hpp`, `line_buffer.cpp` | `LineBuffer`, rebuilt on `ByteBuffer`. Two planted bug sites (TODOs 6 and 7). |
| `line_buffer_test.cpp` | Unit tests for `LineBuffer` and `Connection`. Provided. |
| `connection.hpp` | `Connection`: one client's state. Provided, complete. Read it: it's the rule of zero in action. |
| `store.hpp`, `store.cpp` | `KvStore` from topic 6. Provided, complete. |
| `commands.hpp`, `commands.cpp` | `handle_command`: the `SET`/`GET`/`DEL`/`SIZE`/`QUIT` commands. Provided, complete. |
| `mux.hpp`, `mux.cpp` | Connection handling. Planted bugs (TODOs 8 to 10), and two functions for you (TODOs 11 and 12). |
| `main.cpp` | `main` and argument checking. Provided, complete. |
| `run_tests.sh` | Builds and runs all four unit tests, then builds kvmux and runs every scenario. |
| `tests/` | 13 scenarios: an `args` file, input files in `in/`, and expected output. |

## What kvmux does

```
./kvmux CHUNK SNAPSHOT CLIENT...
```

`CHUNK` is how many bytes kvmux reads from a client per turn (1 to 4096). `SNAPSHOT` is the file to save the store to at the end. Each `CLIENT` is a file of commands, one per line. A client's **name** is its file name without the folder and without `.txt`: `alice.txt` is `alice`.

### Startup

kvmux opens every client file, in order, and prints this after each one:

```
connected alice (open fds: 1)
```

`open fds` is `Fd::open_count()` at that moment. If a client file can't be opened, kvmux stops with an error (see "Errors" below). The clients opened before it are closed by their destructors on the way out.

### Serving: rounds

kvmux serves clients in **rounds**. In each round it visits the connections in vector order, starting at index 0, and for each one it does **one** `read_some(CHUNK)`:

1. **0 bytes means end of file: the client has gone.** If the client's buffer still holds bytes (an unfinished last line), first print
   `[alice] dropped 7 bytes of unterminated input`. Then disconnect the client.
2. **Otherwise**, feed the bytes into the client's `LineBuffer`, and handle every complete line in it, in order:
   - A line that's empty after trimming spaces and tabs is skipped, and doesn't count as a command.
   - Every other line counts as a command for this client (`Connection::commands`).
   - `JOIN path` (upper case, one space) opens another client file and adds it **at the end of the vector**. On success, print `connected NAME (open fds: N)` for the new client, then reply `OK` to the one that asked. On failure, reply `ERR ` followed by the exception's `what()`. The new client gets its first turn when the loop reaches it, which can be in the same round.
   - Everything else goes to `handle_command`, and its reply is printed as `[alice] REPLY`.
   - If the reply says to close (`QUIT`), disconnect the client right after printing `[alice] BYE`. Any lines still in its buffer are thrown away without a message.
3. After its lines, if the client's `LineBuffer` is `overlong()` (more than 1024 bytes with no newline), reply `ERR line too long` and disconnect it.

**Disconnecting** a client removes it from the vector (keeping the others in order) and prints

```
disconnected alice (commands: 9, open fds: 0)
```

with `open fds` counted after its descriptor has been closed. The client that was after it is now at the same index, and it's served next.

When the vector is empty, kvmux prints `all clients disconnected, N keys in store`, writes the snapshot with `prepare_snapshot` and `commit()`, and prints `saved N keys to SNAPSHOT`. The snapshot has one `key value` line per entry, in the store's order.

### Commands (provided in `commands.cpp`)

| Line | Reply |
|---|---|
| `SET key value` | `OK`. The value is the rest of the line, trimmed; it may contain spaces. |
| `GET key` | the value, or `(nil)` |
| `DEL key` | `1` if the key was there, `0` if not |
| `SIZE` | the number of keys |
| `QUIT` | `BYE`, then the client is disconnected |
| anything else | `ERR unknown command 'WORD'`, or `ERR usage: ...` for wrong arguments |

Command names are case-insensitive. The store holds at most 10 keys; an 11th gets `ERR store full (max_keys 10)`. Lines may end with `\r\n`.

### Errors

- Wrong number of arguments: `usage: kvmux CHUNK SNAPSHOT CLIENT...` on stderr, exit status 2.
- Bad `CHUNK`: `kvmux: CHUNK must be a whole number from 1 to 4096` on stderr, exit status 2.
- Any exception that reaches `main`: `kvmux: WHAT (errno N)` for a `std::system_error`, `kvmux: WHAT` for anything else, on stderr, exit status 1. If this happens, the old snapshot (if there was one) must be unchanged and no `.tmp` file may be left behind.

### An example

`tests/02-two-clients` runs `./kvmux 5 snapshot.txt alice.txt bob.txt` with 5-byte chunks:

```
alice.txt:              bob.txt:
SET color red           SET shape circle
GET color               GET color
SET color blue          GET color
GET shape               SIZE
```

```
connected alice (open fds: 1)
connected bob (open fds: 2)
[alice] OK
[bob] OK
[alice] red
[bob] red
[alice] OK
[bob] blue
[bob] 2
[alice] circle
disconnected bob (commands: 4, open fds: 1)
disconnected alice (commands: 4, open fds: 0)
all clients disconnected, 2 keys in store
saved 2 keys to snapshot.txt
```

Work through the first few rounds on paper once. In round 1, alice's 5 bytes are `SET c` and bob's are `SET s`: no complete line yet, so nothing is printed. alice's first line only completes in round 3. Bob's second `GET color` sees `blue` because alice's `SET color blue` was handled earlier in the same round.

## Rules for the whole exercise

- No `new`, `delete`, `malloc` or raw `close()` outside `fd.cpp` and `byte_buffer.cpp`. Every descriptor lives in an `Fd`.
- `ByteBuffer` must manage its memory itself with `new[]`/`delete[]`: no `std::string`, `std::vector` or `std::unique_ptr` inside it. (`std::string_view` for parameters and return values is fine.)
- No `vector::erase` or `vector::insert` in `disconnect` (TODO 11). The point is to see the moves.
- Every move constructor and move assignment you write is `noexcept`, and correct for self-move-assignment.
- `.hpp` headers, `#pragma once`, members in initializer lists or default member initializers.
- Zero warnings with `-Wall -Wextra`, no sanitizer output, no `[[maybe_unused]]` left in code you wrote.
- No `<algorithm>` yet. Catch by `const&`.

## What you need to do

### Part A: moving an `Fd` (`fd.cpp`)

Read the new parts of `fd.hpp` and lesson section 5. The topic 6 functions in `fd.cpp` are a reference version so that everyone starts from the same place. If you'd rather keep yours, paste them in over the reference ones.

```
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined fd.cpp fd_test.cpp -o fd_test && ./fd_test
```

1. **TODO 1: the move constructor.** Take over `other`'s descriptor in the initializer list, and leave `other` owning nothing. Should `open_count_` change? (Read the header comment.)
2. **TODO 2: move assignment.** Three things to get right: the descriptor this object owned before, `open_count_`, and `a = std::move(a)`. Two of your topic 6 functions do almost all of it. Before you write it, trace what your version does for self-assignment, line by line.
3. **TODO 3: `read_some`.** One `::read()` of at most `max` bytes, straight into a `std::string` that you've sized to `max` first (`std::string buf(max, '\0');` and `buf.data()`), then `resize` it to what you got. Retry on `EINTR`, throw like `read_all` on other errors. Note what you return and how (lesson 12.2).

**Goal for Part A:** `All Fd tests passed`, zero warnings, no sanitizer output. `test_vector_of_fds` is the one that matters most: it does exactly what kvmux and the server do.

### Part B: `ByteBuffer`, designed by you (`byte_buffer.hpp`, `byte_buffer.cpp`)

**TODO 4.** This is the one class in the exercise that needs all five special member functions, and it's yours from scratch: the header, the members, the definitions. `byte_buffer_test.cpp` uses every part of it, so read that file as part of the spec. It's the hardest part of the exercise, and the one most worth getting right.

A `ByteBuffer` owns a heap array of bytes (`char`), allocated with `new[]`, and keeps track of how many bytes are in use (`size`) and how many the array can hold (`capacity`). It must provide:

- **A default constructor**: empty, capacity 0, allocates nothing, can't throw.
- **`explicit ByteBuffer(std::string_view bytes)`**: holds a copy of `bytes`, with capacity exactly `bytes.size()`. Allocates nothing for an empty view.
- **A destructor** that frees the array.
- **A copy constructor**: a new array holding the same bytes, with capacity equal to the source's **size** (not its capacity). Allocates nothing if the source is empty.
- **Copy assignment**: afterwards the target holds the same bytes as the source, in its own array. It must survive self-assignment, and if an allocation throws, the target must be unchanged (lesson section 11).
- **A move constructor and move assignment**, both `noexcept`. They take the source's array without allocating anything, and leave the source **empty with capacity 0** (this class's documented moved-from state). Move assignment frees the target's old array. Self-move-assignment changes nothing.
- **`void append(std::string_view bytes)`** adds bytes at the end. If they don't fit, grow: the new capacity is the **largest** of 16, twice the old capacity, and `size() + bytes.size()`. Growing means: allocate the new array, copy the old bytes and the new ones into it, free the old one. **`append` must work when `bytes` is a view into this same buffer** (the test does `b.append(b.view())`). Think about which order those steps must happen in.
- **`void consume(std::size_t n)`** removes the first `n` bytes by moving the rest to the **front of the same array** (`std::memmove`). The capacity doesn't change. If `n > size()`, throw `std::out_of_range` and change nothing.
- **`void clear()`**: size 0, capacity unchanged. Can't throw.
- **`std::string_view view()`**, **`size()`**, **`capacity()`**, **`empty()`**: all work on a `const ByteBuffer`, and none can throw.
- **`static long allocation_count()`**: how many times `ByteBuffer` has called `new[]` since the program started. The tests use it to prove that moves don't allocate and copies do.

Decisions that are yours, and that you should be able to defend: the members and their types, which functions are `noexcept`, which are defined in the header, and how you write copy assignment (copy-and-swap or not). Two hints: `std::memcpy` and `std::memmove` are in `<cstring>`; and calling either with a null pointer is undefined behavior **even for 0 bytes**, which UBSan reports. An empty `ByteBuffer` has a null array, so check before you copy.

```
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined byte_buffer.cpp byte_buffer_test.cpp -o byte_buffer_test && ./byte_buffer_test
```

**Goal for Part B:** `All ByteBuffer tests passed`, zero warnings, no sanitizer output, and no leak report from ASan when the program exits. My version is about 35 lines of header and 75 of source.

### Part C: moving an `AtomicFile` (`atomic_file.hpp`, `atomic_file.cpp`)

**TODO 5.** `atomic_file_test.cpp` won't compile until this is done, because it has a function that returns a named `AtomicFile` (lesson 12.2). The reference `AtomicFile` is topic 6's; you can paste in your own instead.

1. **Sink parameter.** Change the constructor to take `std::string path` **by value** and move it into `path_`. Then check every initializer after it uses `path_`, not the moved-from `path` (lesson 12.4).
2. **Make it movable.** Declare and write a move constructor and move assignment, both `noexcept`. Before you write them, decide what a moved-from `AtomicFile` is. The tests require: its destructor deletes **nothing** (the temp file belongs to the new object now); `write()` and `commit()` on it throw `std::logic_error`; `committed()` on it is false. Move assignment into an `AtomicFile` that still has an uncommitted temp file must close and delete that temp file first, because it's being abandoned.

You'll almost certainly need to change more than the two new functions: the topic 6 version uses `committed_` to mean "the destructor has nothing to clean up", and that's no longer the only case. Try `= default` for both moves first, if you like, and read which tests fail and why (lesson 7.2). Then write them properly.

```
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined fd.cpp atomic_file.cpp atomic_file_test.cpp -o atomic_file_test && ./atomic_file_test
```

**Goal for Part C:** `All AtomicFile tests passed`, zero warnings, no sanitizer output, and `ls af_test*` shows nothing afterwards.

### Part D: `LineBuffer` and `Connection`

```
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined fd.cpp byte_buffer.cpp line_buffer.cpp line_buffer_test.cpp -o line_buffer_test && ./line_buffer_test
```

4. **TODO 6.** With your `ByteBuffer` working, `line_buffer_test.cpp` doesn't compile: four `static_assert`s say that moving a `LineBuffer` or a `Connection` isn't `noexcept`. Nothing in `line_buffer.hpp` mentions moving at all. Find the cause (lesson section 10.2) and fix it by **removing** code, not adding it. Then answer written question 2.
5. **TODO 7: `next_line` has two planted bugs.** g++ warns about one of them. The other is silent: no warning, no sanitizer error, and the right answer whenever a chunk holds just one line. The test with several lines in one feed shows it. Fix both without changing what the function returns (lesson 8.4 and 12.3).

**Goal for Part D:** `All LineBuffer tests passed`, zero warnings.

### Part E: kvmux (`mux.cpp`)

Now `sh run_tests.sh` builds everything. Do the TODOs in this order, and rerun the script after each one.

6. **TODO 8: `open_connection` doesn't compile.** Read the whole error, starting from the first `error:` line. It names a function you never called. Fix it without removing the `std::move` (lesson 6.2).
7. **TODO 11: `disconnect`.** Remove `conns[i]` by moving every later element down one place, then `pop_back()`. No `erase`. Then print the line from `mux.hpp`. Draw the vector before you write it (lesson 14.3): which information about the client is gone after the first move, and which `Fd` function closes its descriptor?
8. **TODO 12: `prepare_snapshot`.** Make the `AtomicFile` a named local, write the entries, `return` it. One line of thought before you write the `return`: lesson 12.3.
9. **TODO 9: the `connected` lines are wrong.** Every scenario fails on stdout now. Compare your output with `expected-stdout.txt` and fix `connect_all`.
10. **TODO 10: `06-join` crashes.** ASan reports `heap-use-after-free`. Read the stack trace, then read lesson 8.3. Fix it so that the output stays exactly as specified. There's more than one good fix; pick one and be ready to say why. (Written question 5.)

**Goal for Part E:** `sh run_tests.sh` prints all four unit tests passing and `13 passed, 0 failed`, with zero warnings and no sanitizer output.

## Written questions

Put them in `ANSWERS.md`. Short answers, a few sentences or bullets each.

1. **tracer.cpp.** Which of your predictions were wrong? In one sentence each: why does part 5 do a move when part 4 does none, and why does part 10 copy when part 9 moves?
2. **TODO 6.** `~LineBuffer() = default;` does nothing at all. Why did it make the `static_assert`s fail? Before your fix, which constructor did `LineBuffer b{std::move(a)};` actually call, and why did it compile?
3. **Owner vs location.**
   (a) In TODO 7's silent bug, which object owned the bytes `line` was viewing, and what was at that address after `consume`? Why was the answer still right when a chunk held only one line?
   (b) `std::string s = ...; std::string_view v = s; std::string t = std::move(s);` What does `v` show afterwards if `s` was `"hi"`? And if `s` was 50 characters long? In each case, who owns the characters `v` points at?
4. **Slicing.** What does this print, and why? Does the `std::move` make any difference (two reasons)? What would you store in `errors` instead?
   ```cpp
   std::vector<std::exception> errors;
   try {
       load_config("bad.conf");             // throws ParseError("bad.conf:3: unknown key 'colour'")
   } catch (const ParseError& e) {
       errors.push_back(std::move(e));
   }
   std::cout << errors[0].what() << '\n';
   ```
5. **TODO 10.** Why did the bug only show up in `06-join`, and not in the other scenarios? Which fix did you choose? In the real server, which system call takes the place of `JOIN`?

## Extra (optional)

- **Faster disconnect.** Write a second version of `disconnect` that moves the **last** connection into slot `i` and pops the back. Run the tests: which scenarios change, and why? When would a server prefer this version?
- **Copy assignment without allocating.** Make `ByteBuffer`'s copy assignment reuse the target's array when it's already big enough, and allocate only when it isn't. Is it still strongly exception-safe? Why?
- **Let the tools find the bugs.** Undo TODO 9's fix in a scratch copy, then run `clang-tidy mux.cpp -checks='bugprone-use-after-move' -- -std=c++20`. And compile the original `line_buffer.hpp` with `-Wdeprecated-copy-dtor` added: what does g++ say about TODO 6 that `-Wall -Wextra` didn't?

## What to send back

Paste into the thread: your `fd.cpp` move functions and `read_some`, `byte_buffer.hpp` and `byte_buffer.cpp`, your `AtomicFile` changes, the TODO 6 and 7 fixes, `mux.cpp`, `ANSWERS.md`, and the output of `sh run_tests.sh`. Parts A and B can come back first on their own: `ByteBuffer` is the heart of the topic, and it's worth getting it reviewed before everything else is built on it.
